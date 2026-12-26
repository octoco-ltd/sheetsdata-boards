idf_component_register(SRCS "main.c" "rules.c" "messages.c" "form.c" "power.c" "sensors.c"
                            "settings.c" "network.c" "setup.c"
    PRIV_REQUIRES esp_adc esp_driver_gpio esp_driver_i2c esp_timer esp_wifi
                  esp_http_server nvs_flash mqtt esp_netif esp_event lwip
    EMBED_TXTFILES "setup.html")
