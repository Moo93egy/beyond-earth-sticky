idf_component_register(
    SRCS "main.c" "st_slots.c" "st_touch.c" "st_board.cpp" "st_app.c" "st_ui.c" "st_scene.c" "st_art.c" "st_canvas.c" "st_font_data.c" "mv_view.c"
         "game/be_sim.c" "game/be_rival.c" "game/be_age.c" "game/be_peril.c" "game/be_trip.c" "game/be_house.c" "game/be_war.c" "game/be_era.c" "game/be_art.c" "game/be_paint.c" "game/be_scene.c" "game/be_world.c"
         "game/be_town.c" "game/be_colony.c" "game/be_title.c"
    INCLUDE_DIRS "." "game"
    REQUIRES app_update bq27220 esp_driver_gpio esp_driver_i2c esp_driver_ledc esp_driver_spi esp_hw_support esp_partition esp_psram esp_timer
             gt911 nvs_flash seeed_epaper
)
# the pictures are worth the fast code, and their numbers fit the texts
target_compile_options(${COMPONENT_LIB} PRIVATE -O2 -Wno-format-truncation)
