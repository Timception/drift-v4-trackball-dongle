# SPDX-License-Identifier: MIT

# EC11 is left enabled during ordinary idle so rotation keeps working.
if(CONFIG_SHIELD_DRIFT_LEFT AND CONFIG_PM_DEVICE)
    target_sources(app PRIVATE encoder_power.c)
endif()
