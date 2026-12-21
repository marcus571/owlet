if(CONFIG_ZMK_DISPLAY)
  target_sources(app PRIVATE
    custom_status_screen.c       # 核心入口
    behavior_screen_swap.c       # 快捷键 Behavior
    screen_power.c               # 屏幕 LDO 使能（深睡断电）
    widgets/screen.c             # 多屏调度核心
    widgets/screen_charge.c      # 充电参数屏
    widgets/battery.c
    widgets/output.c
    widgets/layer.c
    widgets/util.c
    assets/images.c
  )
endif()
