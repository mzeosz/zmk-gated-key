if ((NOT CONFIG_ZMK_SPLIT) OR CONFIG_ZMK_SPLIT_ROLE_CENTRAL)
	target_sources_ifdef(CONFIG_ZMK_BEHAVIOR_GATED_KEY app PRIVATE src/behaviors/behavior_gated_key.c)

  zephyr_include_directories(include)
endif()
