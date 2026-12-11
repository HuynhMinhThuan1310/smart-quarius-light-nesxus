idf_component_register(SRCS "advanced_https_ota_example.c"
                    INCLUDE_DIRS "."
                    REQUIRES esp_https_ota protocol_examples_common nvs_flash app_update esp_http_client esp_netif esp_wifi
                    # Embed the server root certificate into the final binary
                    EMBED_TXTFILES "${CMAKE_CURRENT_SOURCE_DIR}/../server_certs/ca_cert.pem")
