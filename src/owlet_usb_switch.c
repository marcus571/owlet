/*
 * owlet_usb_switch.c
 * 路径：src/owlet_usb_switch.c
 *
 * 2026-12-02（最小验证固件：IINDET_EN 重新检测 + PSEL 先低）
 *   目的：验证"插入时按 PSEL 锁了默认 500mA，之后只写 IINDPM 未触发重新检测"假说。
 *   1) init 先驱动 PSEL 低（GPIO 高=MOSFET 导通=PSEL 低=2.4A 档），再 init_regs；
 *   2) 进入 host 后置 REG07 bit7 IINDET_EN=1 + 20ms，再写 IINDPM/ICHG（仅一次）；
 *   3) 500ms 快速采样 REG00/06/07/08/0A 上屏，便于观察跳变。
 *   仅用于定位；验证后回退正式逻辑。REG06 只读不改（单因子）。
 */

#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/drivers/i2c.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/logging/log.h>
#include <string.h>

#include <zmk/usb.h>
#include <zmk/battery.h>
#include <zmk/event_manager.h>
#include <zmk/events/usb_conn_state_changed.h>

#include "owlet_charger_event.h"

LOG_MODULE_REGISTER(owlet_usb_switch, CONFIG_ZMK_LOG_LEVEL);

ZMK_EVENT_IMPL(owlet_charger_state_changed);

#define BQ25601_NODE           DT_NODELABEL(bq25601)
#define BQ25601_ADDR           CONFIG_OWLET_CHARGER_I2C_ADDR
#define BQ25601_REG00          0x00
#define BQ25601_REG01          0x01
#define BQ25601_REG02          0x02
#define BQ25601_REG05          0x05
#define BQ25601_REG06          0x06
#define BQ25601_REG07          0x07
#define BQ25601_REG08          0x08
#define BQ25601_REG09          0x09
#define BQ25601_REG0A          0x0A

#define REG00_IINDPM_MASK      0x1F
#define REG00_EN_HIZ           BIT(7)
#define REG01_WD_RST           BIT(6)
#define REG01_CHG_CONFIG       BIT(4)
#define REG01_OTG_CONFIG       BIT(5)
#define REG02_ICHG_MASK        0x3F
#define REG05_WATCHDOG_MASK    (BIT(5) | BIT(4))
#define REG07_BATFET_DIS       BIT(5)
#define REG07_IINDET_EN        BIT(7)

#define MAX17048_ADDR          0x36
#define MAX17048_REG_VCELL     0x02

#define OWLET_FIRST_POLL_DELAY_MS  2000
#define OWLET_HID_REFRESH_DELAY_MS 200
#define OWLET_INT_REFRESH_DELAY_MS 100
#define OWLET_FAST_SAMPLE_MS       500

static const struct device *i2c_dev = DEVICE_DT_GET(DT_BUS(BQ25601_NODE));

static const struct gpio_dt_spec psel_ctl = GPIO_DT_SPEC_GET(BQ25601_NODE, psel_gpios);
static const struct gpio_dt_spec charger_int = GPIO_DT_SPEC_GET(BQ25601_NODE, int_gpios);
static struct gpio_callback charger_int_cb;

static struct k_work_delayable poll_work;
static struct k_work_delayable fast_work;

static int64_t charge_start_time;
static bool powered;
static bool hid_refreshed;
static bool mode_decided;
static bool is_pc_latched;
static bool iindet_done;

static struct owlet_charger_state_changed charger_ev;

static int bq_read_reg(uint8_t reg, uint8_t *val) {
    return i2c_reg_read_byte(i2c_dev, BQ25601_ADDR, reg, val);
}

static int bq_write_reg(uint8_t reg, uint8_t val) {
    return i2c_reg_write_byte(i2c_dev, BQ25601_ADDR, reg, val);
}

static int bq_read_retry(uint8_t reg, uint8_t *val) {
    for (int i = 0; i < 3; i++) {
        if (bq_read_reg(reg, val) == 0) {
            return 0;
        }
        k_msleep(2);
    }
    return -EIO;
}

static void bq25601_keep_host(void) {
    uint8_t val;
    if (bq_read_reg(BQ25601_REG05, &val) == 0) {
        if (val & REG05_WATCHDOG_MASK) {
            bq_write_reg(BQ25601_REG05, (uint8_t)(val & ~REG05_WATCHDOG_MASK));
        }
    }
}

static void bq25601_clear_batfet_dis(void) {
    uint8_t val;
    if (bq_read_reg(BQ25601_REG07, &val) == 0) {
        if (val & REG07_BATFET_DIS) {
            bq_write_reg(BQ25601_REG07, (uint8_t)(val & ~REG07_BATFET_DIS));
        }
    }
}

static void bq25601_init_regs(void) {
    uint8_t val;
    if (bq_read_reg(BQ25601_REG01, &val) == 0) {
        bq_write_reg(BQ25601_REG01, (uint8_t)(val | REG01_WD_RST));
        k_msleep(10);
    }
    bq25601_keep_host();
    bq25601_clear_batfet_dis();
    if (bq_read_reg(BQ25601_REG0A, &val) == 0) {
        val |= BIT(1) | BIT(0);
        bq_write_reg(BQ25601_REG0A, val);
    }
}

static void bq25601_force_enable(void) {
    uint8_t val;
    if (bq_read_reg(BQ25601_REG00, &val) == 0) {
        if (val & REG00_EN_HIZ) {
            bq_write_reg(BQ25601_REG00, (uint8_t)(val & ~REG00_EN_HIZ));
        }
    }
    if (bq_read_reg(BQ25601_REG01, &val) == 0) {
        uint8_t want = (uint8_t)((val | REG01_CHG_CONFIG) & ~REG01_OTG_CONFIG);
        if (want != val) {
            bq_write_reg(BQ25601_REG01, want);
        }
    }
}

/* 强制输入电流检测：置 IINDET_EN=1，等芯片重新读 PSEL 并更新实际限流 */
static void bq25601_force_iindet(void) {
    uint8_t val;
    if (bq_read_reg(BQ25601_REG07, &val) == 0) {
        bq_write_reg(BQ25601_REG07, (uint8_t)(val | REG07_IINDET_EN));
        k_msleep(20);
    }
}

static uint16_t ichg_round_to_step(uint16_t ma) {
    uint16_t code = (ma + 30) / 60;
    if (code > 50) {
        code = 50;
    }
    return code * 60;
}

static uint16_t read_ichg_actual_ma(void) {
    uint8_t val;
    if (bq_read_retry(BQ25601_REG02, &val) == 0) {
        return (uint16_t)(val & REG02_ICHG_MASK) * 60;
    }
    return 0;
}

static void write_ichg_ma(uint16_t ma) {
    uint8_t val;
    if (bq_read_retry(BQ25601_REG02, &val) == 0) {
        uint16_t code = ma / 60;
        if (code > 50) {
            code = 50;
        }
        bq_write_reg(BQ25601_REG02, (val & ~REG02_ICHG_MASK) | code);
    }
}

static uint16_t read_iindpm_actual_ma(void) {
    uint8_t val;
    if (bq_read_retry(BQ25601_REG00, &val) == 0) {
        return (uint16_t)((val & REG00_IINDPM_MASK) + 1) * 100;
    }
    return 0;
}

static void write_iindpm_ma(uint16_t ma) {
    uint8_t val;
    if (bq_read_retry(BQ25601_REG00, &val) == 0) {
        uint16_t code = (ma > 100) ? ((ma - 100) / 100) : 0;
        if (code > 31) {
            code = 31;
        }
        bq_write_reg(BQ25601_REG00, (val & ~(REG00_IINDPM_MASK | REG00_EN_HIZ)) | code);
    }
}

static uint8_t read_chrg_stat(void) {
    uint8_t val;
    if (bq_read_retry(BQ25601_REG08, &val) == 0) {
        return (val >> 3) & 0x03;
    }
    return 0;
}

static uint8_t read_therm_stat(void) {
    uint8_t val;
    if (bq_read_retry(BQ25601_REG08, &val) == 0) {
        return (val >> 1) & 0x01;
    }
    return 0;
}

static uint16_t read_battery_voltage_mv(void) {
    uint8_t buf[2];
    if (i2c_burst_read(i2c_dev, MAX17048_ADDR, MAX17048_REG_VCELL, buf, 2) != 0) {
        return 0;
    }
    uint16_t raw = ((uint16_t)buf[0] << 8) | buf[1];
    return (uint16_t)((raw * 125) / 1600);
}

static uint8_t read_battery_soc(void) {
    uint8_t soc = zmk_battery_state_of_charge();
    if (soc > 100) {
        soc = 0;
    }
    return soc;
}

static void fill_debug(void) {
    bq_read_retry(BQ25601_REG00, &charger_ev.dbg_reg00);
    bq_read_retry(BQ25601_REG06, &charger_ev.dbg_reg06);
    bq_read_retry(BQ25601_REG07, &charger_ev.dbg_reg07);
    bq_read_retry(BQ25601_REG08, &charger_ev.dbg_reg08);
    bq_read_retry(BQ25601_REG0A, &charger_ev.dbg_reg0A);
    charger_ev.chrg_stat = (charger_ev.dbg_reg08 >> 3) & 0x03;
    charger_ev.therm_stat = (charger_ev.dbg_reg08 >> 1) & 0x01;
}

static void fast_sample_handler(struct k_work *work) {
    ARG_UNUSED(work);
    if (!powered) {
        return;
    }
    k_work_reschedule(&fast_work, K_MSEC(OWLET_FAST_SAMPLE_MS));
    fill_debug();
    raise_owlet_charger_state_changed(charger_ev);
}

static void poll_handler(struct k_work *work) {
    ARG_UNUSED(work);

    k_work_reschedule(&poll_work, K_MSEC(CONFIG_OWLET_CHARGER_POLL_INTERVAL_MS));

    bq25601_keep_host();
    bq25601_clear_batfet_dis();

    int64_t elapsed_ms = k_uptime_get() - charge_start_time;
    bool is_pc_raw = zmk_usb_is_hid_ready();

    if (!mode_decided && (is_pc_raw || elapsed_ms >= OWLET_FIRST_POLL_DELAY_MS)) {
        is_pc_latched = is_pc_raw;
        mode_decided = true;
    }

    bq25601_force_enable();
    gpio_pin_set_dt(&psel_ctl, 1);

    if (mode_decided) {
        bool is_pc = is_pc_latched;

        /* 仅首次：强制一次输入电流检测，让芯片按当前 PSEL 重读限流 */
        if (!iindet_done) {
            bq25601_force_iindet();
            iindet_done = true;
        }

        uint16_t target_iindpm = is_pc ? CONFIG_OWLET_CHARGER_SDP_IINDPM_MA
                                       : CONFIG_OWLET_CHARGER_DCP_IINDPM_MA;
        uint16_t target_ichg = ichg_round_to_step(
            is_pc ? CONFIG_OWLET_CHARGER_SDP_ICHG_MA : CONFIG_OWLET_CHARGER_DCP_ICHG_MA);

        uint16_t cur_iindpm = read_iindpm_actual_ma();
        if (cur_iindpm != target_iindpm) {
            write_iindpm_ma(target_iindpm);
        }
        uint16_t cur_ichg = read_ichg_actual_ma();
        if (cur_ichg != target_ichg) {
            write_ichg_ma(target_ichg);
            cur_ichg = read_ichg_actual_ma();
        }

        charger_ev.vbus_stat = is_pc ? 1 : 3;
        charger_ev.ichg_ma = (cur_ichg != 0) ? cur_ichg : target_ichg;
    } else {
        charger_ev.vbus_stat = 0;
        charger_ev.ichg_ma = CONFIG_OWLET_CHARGER_DEFAULT_ICHG_MA;
    }

    charger_ev.is_charging = true;
    fill_debug();
    charger_ev.battery_soc = read_battery_soc();
    charger_ev.battery_voltage_mv = read_battery_voltage_mv();
    charger_ev.charge_duration_s = (uint32_t)(elapsed_ms / 1000);

    raise_owlet_charger_state_changed(charger_ev);
}

static void publish_initial_state(void) {
    charger_ev.is_charging = true;
    charger_ev.vbus_stat = 0;
    charger_ev.chrg_stat = read_chrg_stat();
    charger_ev.therm_stat = read_therm_stat();
    charger_ev.ichg_ma = CONFIG_OWLET_CHARGER_DEFAULT_ICHG_MA;
    charger_ev.battery_soc = read_battery_soc();
    charger_ev.battery_voltage_mv = read_battery_voltage_mv();
    charger_ev.charge_duration_s = 0;

    raise_owlet_charger_state_changed(charger_ev);
}

static int usb_switch_cb(const zmk_event_t *eh) {
    const struct zmk_usb_conn_state_changed *ev = as_zmk_usb_conn_state_changed(eh);
    if (!ev) return ZMK_EV_EVENT_BUBBLE;

    if (ev->conn_state != ZMK_USB_CONN_NONE) {
        if (!powered) {
            powered = true;
            hid_refreshed = false;
            mode_decided = false;
            iindet_done = false;
            charge_start_time = k_uptime_get();

            gpio_pin_set_dt(&psel_ctl, 1);
            publish_initial_state();
            k_work_reschedule(&poll_work, K_MSEC(OWLET_FIRST_POLL_DELAY_MS));
            k_work_reschedule(&fast_work, K_MSEC(OWLET_FAST_SAMPLE_MS));
        }

        if (!hid_refreshed && zmk_usb_is_hid_ready()) {
            hid_refreshed = true;
            k_work_reschedule(&poll_work, K_MSEC(OWLET_HID_REFRESH_DELAY_MS));
        }
    } else {
        powered = false;
        hid_refreshed = false;
        mode_decided = false;
        iindet_done = false;
        k_work_cancel_delayable(&poll_work);
        k_work_cancel_delayable(&fast_work);
        gpio_pin_set_dt(&psel_ctl, 1);
        memset(&charger_ev, 0, sizeof(charger_ev));
        raise_owlet_charger_state_changed(charger_ev);
    }
    return ZMK_EV_EVENT_BUBBLE;
}

ZMK_LISTENER(owlet_usb_switch, usb_switch_cb);
ZMK_SUBSCRIPTION(owlet_usb_switch, zmk_usb_conn_state_changed);

static void charger_int_isr(const struct device *dev, struct gpio_callback *cb,
                            uint32_t pins) {
    ARG_UNUSED(dev);
    ARG_UNUSED(cb);
    ARG_UNUSED(pins);

    if (powered) {
        k_work_schedule(&poll_work, K_MSEC(OWLET_INT_REFRESH_DELAY_MS));
    }
}

static int owlet_usb_switch_init(void) {
    k_work_init_delayable(&poll_work, poll_handler);
    k_work_init_delayable(&fast_work, fast_sample_handler);

    if (!device_is_ready(i2c_dev)) {
        LOG_ERR("I2C device not ready");
        return -ENODEV;
    }

    /* 关键：先驱动 PSEL 低（GPIO 高=MOSFET 导通=PSEL 低=2.4A 档），再做寄存器初始化 */
    gpio_pin_configure_dt(&psel_ctl, GPIO_OUTPUT_ACTIVE);
    gpio_pin_set_dt(&psel_ctl, 1);

    bq25601_init_regs();
    bq25601_force_enable();

    gpio_pin_configure_dt(&charger_int, GPIO_INPUT | GPIO_PULL_UP);
    gpio_init_callback(&charger_int_cb, charger_int_isr, BIT(charger_int.pin));
    gpio_add_callback(charger_int.port, &charger_int_cb);
    gpio_pin_interrupt_configure_dt(&charger_int, GPIO_INT_EDGE_FALLING);

    return 0;
}
SYS_INIT(owlet_usb_switch_init, APPLICATION, 80);
