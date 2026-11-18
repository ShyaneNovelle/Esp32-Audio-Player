idf_component_register(SRCS "Untitled-1.cpp" "audio_player.cpp"
                       INCLUDE_DIRS ".")

spiffs_create_partition_image(storage ../spiffs FLASH_IN_PROJECT)