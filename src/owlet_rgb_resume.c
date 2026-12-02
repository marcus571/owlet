/*
 * owlet_rgb_resume.c
 * 路径：src/owlet_rgb_resume.c
 *
 * 2026-12-02（方案A）：跨睡眠恢复灯带"进空闲前"的亮/灭。
 *   - desired(用户期望态) 在每次进空闲、灭灯之前捕获并持久化(NVS)；空闲灭灯不改变它。
 *   - 进睡眠写 sleeping=1；唤醒(复位启动)后首个 ACTIVE 按 desired 恢复并清 sleeping。
 *   - 冷启动(无 sleeping)不自动亮，保住 ON_START=n；空闲→按键恢复走 idle_off 记忆。
 *   - 本模块自管空闲灭/亮(AUTO_OFF_IDLE=n)，避免与 ZMK auto-off 的监听顺序竞态。
 *   仅 RGB 启用时编译。
 */

#include <zephyr/kernel.h>
#include <zephyr/settings/settings.h>
#include <zephyr/logging/log.h>

#include <zmk/activity.h>
#include <zmk/events/activity_state_changed.h>
#include <zmk/rgb_underglow.h>
#include <zmk/event_manager.h>

#if IS_ENABLED(CONFIG_ZMK_RGB_UNDERGLOW)

LOG_MODULE_REGISTER(owlet_rgb_resume, CONFIG_ZMK_LOG_LEVEL);

static bool rgb_desired;    /* 用户期望态（进空闲前），持久化 */
static bool sleeping_flag;  /* 进睡眠置1，持久化；唤醒恢复后清0 */
static bool idle_off;       /* 本会话内因空闲灭过灯 */
static bool wake_restored;  /* 本 boot 是否已做唤醒恢复 */

static int owlet_rgb_settings_set(const char *name, size_t len,
                                  settings_read_cb read_cb, void *cb_arg) {
    const char *next;
    if (settings_name_steq(name, "desired", &next) && !next) {
        if (len != sizeof(bool)) {
            return -EINVAL;
        }
        read_cb(cb_arg, &rgb_desired, sizeof(rgb_desired));
        return 0;
    }
    if (settings_name_steq(name, "sleeping", &next) && !next) {
        if (len != sizeof(bool)) {
            return -EINVAL;
        }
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

static void apply_desired(void) {
    if (rgb_desired) {
        zmk_rgb_underglow_on();
    } else {
        zmk_rgb_underglow_off();
    }
}

static int rgb_resume_cb(const zmk_event_t *eh) {
    const struct zmk_activity_state_changed *ev = as_zmk_activity_state_changed(eh);
    if (!ev) {
        return ZMK_EV_EVENT_BUBBLE;
    }

    bool cur;
    switch (ev->state) {
    case ZMK_ACTIVITY_IDLE:
        /* 灭灯前捕获用户期望态；灭灯本身不改变 desired */
        if (zmk_rgb_underglow_get_state(&cur) == 0) {
            save_desired(cur);
        }
        zmk_rgb_underglow_off();
        idle_off = true;
        break;

    case ZMK_ACTIVITY_ACTIVE:
        if (!wake_restored) {
            wake_restored = true;
            if (sleeping_flag) {
                /* 睡眠唤醒：恢复进空闲前的态 */
                apply_desired();
                save_sleeping(false);
                idle_off = false;
                break;
            }
        }
        if (idle_off) {
            /* 空闲→按键：恢复期望态 */
            apply_desired();
            idle_off = false;
        }
        /* 冷启动首个 ACTIVE：不动作，保住 ON_START=n */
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

#endif /* CONFIG_ZMK_RGB_UNDERGLOW */
