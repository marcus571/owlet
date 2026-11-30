/*
 * screen_power.c
 * 路径：boards/shields/owlet_view/screen_power.c
 *
 * 屏幕供电 LDO 使能控制（shield 级，仅带屏键盘编译）。
 * - 开机早期（POST_KERNEL 10，早于 SPI/ls0xx 初始化）拉高 enable-gpios 供电，
 *   保证屏幕控制器上电后再初始化；
 * - 订阅活动状态：深睡(SLEEP)拉低断电，ACTIVE/IDLE 保持/恢复供电；
 * - 深睡唤醒即复位，本 init 重新上电，无需额外唤醒逻辑。
 * 板级 P0.13 ext-power（灯带）不受影响。
 */

#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/devicetree.h>
#include <zephyr/drivers/gpio.h>
#include <zmk/activity.h>
#include <zmk/event_manager.h>
#include <zmk/events/activity_state_changed.h>

#define SCREEN_POWER_NODE DT_NODELABEL(screen_power)

#if DT_NODE_EXISTS(SCREEN_POWER_NODE)

static const struct gpio_dt_spec screen_ldo =
    GPIO_DT_SPEC_GET(SCREEN_POWER_NODE, enable_gpios);

static int screen_power_activity_cb(const zmk_event_t *eh) {
    const struct zmk_activity_state_changed *ev = as_zmk_activity_state_changed(eh);
    if (!ev) {
        return ZMK_EV_EVENT_BUBBLE;
    }
    /* 深睡断电；其余状态供电 */
    gpio_pin_set_dt(&screen_ldo, (ev->state == ZMK_ACTIVITY_SLEEP) ? 0 : 1);
    return ZMK_EV_EVENT_BUBBLE;
}
ZMK_LISTENER(owlet_screen_power, screen_power_activity_cb);
ZMK_SUBSCRIPTION(owlet_screen_power, zmk_activity_state_changed);

static int screen_power_init(void) {
    if (!device_is_ready(screen_ldo.port)) {
        return -ENODEV;
    }
    /* 早于显示设备初始化上电 */
    gpio_pin_configure_dt(&screen_ldo, GPIO_OUTPUT_ACTIVE);
    return 0;
}
SYS_INIT(screen_power_init, POST_KERNEL, 10);

#endif /* DT_NODE_EXISTS(SCREEN_POWER_NODE) */
