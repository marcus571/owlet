# ============================================================
# 仓库根目录 CMakeLists.txt
# 路径：CMakeLists.txt
# 共享驱动编译 + 暴露 include/ 头文件路径（驱动↔UI 事件接口）。
# 2026-12-21：挂 owlet_battery_alert（MAX17048 低电量报警，共享、不依赖屏幕）。
# ============================================================
target_sources_ifdef(CONFIG_OWLET_BLE_LED app PRIVATE src/owlet_leds.c)
target_sources_ifdef(CONFIG_OWLET_USB_CHARGER_SWITCH app PRIVATE src/owlet_usb_switch.c)
target_sources_ifdef(CONFIG_OWLET_WDT app PRIVATE src/owlet_wdt.c)
target_sources_ifdef(CONFIG_ZMK_RGB_UNDERGLOW app PRIVATE src/owlet_rgb_resume.c)
target_sources_ifdef(CONFIG_OWLET_BATTERY_ALERT app PRIVATE src/owlet_battery_alert.c)
target_include_directories(app PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include)
