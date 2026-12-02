/*
 * owlet_rgb_resume.c
 * 路径：src/owlet_rgb_resume.c
 *
 * 2026-12-02（方案A + 空闲物理断电，修正 control-gpios）：
 *   板级 ext-power 节点属性为 control-gpios（非 gpios），据此取 EN 脚(P0.13)。
 *   - desired 进空闲灭灯前捕获并持久化；空闲灭灯不改变它。
 *   - 进睡眠写 sleeping=1；唤醒后首个 ACTIVE 按 desired 恢复并清 sleeping。
 *   - 冷启动不自动亮(ON_START=n)；空闲→按键恢复走 idle_off 记忆。
 *   - 空闲灭灯 = underglow_off + EN 拉低物理断电；ACTIVE 恢复 = apply desired + EN 拉高。
 *   仅 RGB 启用时编译。
 */

#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/settings/settings.h>
#include <zephyr/logging/log.h>

#include <zmk/activity.h>
#include <zmk/events/activity_state_changed.h>
#include <zmk/rgb_underglow.h>
#include <zmk/event_manager.h>

#if IS_ENABLED(CONFIG_ZMK_RGB_UNDERGLOW)

#define DT_DRV_COMPAT zmk_ext_power_generic
#if DT_HAS_COMPAT_STATUS_OKAY(zmk_ext_power_generic)
static const struct gpio_dt_spec strip_power =
    GPIO_DT_SPEC_GET(DT_DRV_INST(0), control_gpios);
#define HAS_STRIP_POWER 1
#else
#define HAS_STRIP_POWER 0
#endif

LOG_MODULE_REGISTER(owlet_rgb_resume, CONFIG_ZMK_LOG_LEVEL);

static bool rgb_desired;
static bool sleeping_flag;
static bool idle_off;
static bool wake_restored;

static int owlet_rgb_settings_set(const char *name, size_t len,
                                  settings_read_cb read_cb, void *cb_arg) {
    const char *next;
    if (settings_name_steq(name, "desired", &next) && !next) {
        if (len != sizeof(bool)) return -EINVAL;
        read_cb(cb_arg, &rgb_desired, sizeof(rgb_desired));
        return 0;
    }
    if (settings_name_steq(name, "sleeping", &next) && !next) {
        if (len != sizeof(bool)) return -EINVAL;
        read_cb(cb_arg, &sleeping_flag, sizeof(sleeping_flag));
        return 0;
    }
    return -ENOENT;
}
SETTINGS_STATIC_HANDLER_DEFINE(owlet_rgb_resume, "owlet_rgb", NULL,
                               owlet_rgb_settings_set, NULL, NULL);

static void save_desired(bool v) {
    rgb_desired = v;
    settings_save_one("owlet_rgb/desired", &rgb_desired, sizeof(rgb_desired));
}

static void save_sleeping(bool v) {
    sleeping_flag = v;
    settings_save_one("owlet_rgb/sleeping", &sleeping_flag, sizeof(sleeping_flag));
}

static void strip_power_set(bool on) {
#if HAS_STRIP_POWER
    gpio_pin_set_dt(&strip_power, on ? 1 : 0);
#else
    ARG_UNUSED(on);
#endif
}

static void apply_desired(void) {
    if (rgb_desired) {
        zmk_rgb_underglow_on();
    } else {
        zmk_rgb_underglow_off();
    }
    strip_power_set(true);
}

static int rgb_resume_cb(const zmk_event_t *eh) {
    const struct zmk_activity_state_changed *ev = as_zmk_activity_state_changed(eh);
    if (!ev) return ZMK_EV_EVENT_BUBBLE;

    bool cur;
    switch (ev->state) {
    case ZMK_ACTIVITY_IDLE:
        if (zmk_rgb_underglow_get_state(&cur) == 0) {
            save_desired(cur);
        }
        zmk_rgb_underglow_off();
        strip_power_set(false);   /* 拉低 EN，物理断灯带 */
        idle_off = true;
        break;

    case ZMK_ACTIVITY_ACTIVE:
        if (!wake_restored) {
            wake_restored = true;
            if (sleeping_flag) {
                apply_desired();
                save_sleeping(false);
                idle_off = false;
                break;
            }
        }
        if (idle_off) {
            apply_desired();
            idle_off = false;
        }
        break;

    case ZMK_ACTIVITY_SLEEP:
        save_sleeping(true);
        break;

    default:
        break;
    }
    return ZMK_EV_EVENT_BUBBLE;
}

ZMK_LISTENER(owlet_rgb_resume, rgb_resume_cb);
ZMK_SUBSCRIPTION(owlet_rgb_resume, zmk_activity_state_changed);

static int owlet_rgb_resume_init(void) {
#if HAS_STRIP_POWER
    gpio_pin_configure_dt(&strip_power, GPIO_OUTPUT_ACTIVE);
#endif
    return 0;
}
SYS_INIT(owlet_rgb_resume_init, APPLICATION, 90);

#endif /* CONFIG_ZMK_RGB_UNDERGLOW */
