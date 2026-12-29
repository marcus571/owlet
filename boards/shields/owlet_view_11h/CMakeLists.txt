if(CONFIG_ZMK_DISPLAY)
target_sources(app PRIVATE
  custom_status_screen.c
  behavior_screen_swap.c
  screen_power.c
  widgets/screen.c
  widgets/screen_charge.c
  widgets/screen_diag.c
  widgets/screen_summary.c
  widgets/battery.c
  widgets/output.c
  widgets/layer.c
  widgets/util.c
  assets/images.c
)
endif()
