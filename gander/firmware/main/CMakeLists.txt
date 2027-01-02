set(sources source.c main.c zones.c panel.c outputs.c power.c charger.c store.c net.c messages.c web.c setup.c log.c auth.c)
if(GANDER_SIM)
    list(APPEND sources ../test/sim.c)
else()
    list(APPEND sources board.c i2c.c lora.cpp)
endif()
idf_component_register(SRCS ${sources} INCLUDE_DIRS "." EMBED_TXTFILES setup.html control.html
    PRIV_REQUIRES RadioLib esp_psram esp_adc esp_timer esp_driver_i2c esp_driver_gpio esp_driver_ledc esp_driver_usb_serial_jtag
    nvs_flash esp_wifi mqtt esp_http_server esp_eth mbedtls)
if(GANDER_SIM)
    target_compile_definitions(${COMPONENT_LIB} PRIVATE GANDER_SIM=1)
endif()
target_compile_options(${COMPONENT_LIB} PRIVATE -Wall -Wextra -Werror)
