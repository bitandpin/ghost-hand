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
