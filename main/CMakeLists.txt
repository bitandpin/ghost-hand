idf_component_register(SRCS
                       "main.cpp"
                       "button.cpp"
                       "debounce.cpp"
                       "gesture.cpp"
                       "hid_mouse.cpp"
                       "home_path.cpp"
                       "mode.cpp"
                       "mouse_task.cpp"
                       "status_led.cpp"
                       "usb_descriptors.cpp"
                       INCLUDE_DIRS "."
                       PRIV_REQUIRES esp_driver_gpio nvs_flash led_strip)

target_compile_options(${COMPONENT_LIB} PRIVATE -Wextra -Wshadow)

# The USB stack reads its endpoint 0 size from this definition, so it must
# reach every component that includes the TinyUSB headers.
idf_build_set_property(COMPILE_DEFINITIONS "CFG_TUD_ENDPOINT0_SIZE=${CONFIG_GHOST_USB_EP0_SIZE}" APPEND)
