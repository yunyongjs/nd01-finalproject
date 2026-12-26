# nd01_game — one ESP-IDF app built on the workshop's librobotos_fw.a.
#
# WS_ROOT points at the workshop repo (git submodule). Override with
#   idf.py -DWORKSHOP_DIR=/path/to/firmware-esp32-s3-workshop ...
if(DEFINED WORKSHOP_DIR)
    set(WS_ROOT "${WORKSHOP_DIR}")
elseif(DEFINED ENV{WORKSHOP_DIR})
    set(WS_ROOT "$ENV{WORKSHOP_DIR}")
else()
    set(WS_ROOT "${CMAKE_CURRENT_LIST_DIR}/../../third_party/firmware-esp32-s3-workshop")
endif()
get_filename_component(WS_ROOT "${WS_ROOT}" ABSOLUTE)

set(FW_INC "${WS_ROOT}/include/firmware-esp32-s3-dev")
set(FW_LIB "${WS_ROOT}/lib/librobotos_fw.a")
set(LAB_COMMON "${WS_ROOT}/labs/common")

if(NOT EXISTS "${WS_ROOT}/cmake/board.cmake")
    message(FATAL_ERROR
        "workshop repo not found at ${WS_ROOT}\n"
        "Run: git submodule update --init --recursive")
endif()
include("${WS_ROOT}/cmake/board.cmake")   # sets BOARD (default ws28p) + BOARD_DIR

if(NOT EXISTS "${FW_LIB}")
    message(FATAL_ERROR "missing ${FW_LIB} — see ${WS_ROOT}/lib/README.md")
endif()

file(GLOB APP_SRCS "${CMAKE_CURRENT_SOURCE_DIR}/*.c")
file(GLOB BOARD_SRCS "${BOARD_DIR}/*.c")
# main/ws28p_lcd.c is a faster copy of the ws28p ST7789 driver (80 MHz SPI,
# ping-pong DMA). Use it instead of the workshop's st7789.c on that board.
if(BOARD STREQUAL "ws28p")
    list(FILTER BOARD_SRCS EXCLUDE REGEX ".*/st7789\\.c$")
else()
    list(FILTER APP_SRCS EXCLUDE REGEX ".*/ws28p_lcd\\.c$")
endif()
file(GLOB LAB_COMMON_SRCS "${LAB_COMMON}/*.c")   # lab_beep (sound) + helpers
set(PORT_SRCS
    "${WS_ROOT}/ports/esp_idf.c"
    "${WS_ROOT}/ports/zpeer_null.c"
)

idf_component_register(
    SRCS ${APP_SRCS} ${LAB_COMMON_SRCS} ${PORT_SRCS} ${BOARD_SRCS}
    INCLUDE_DIRS
        "."
        "${LAB_COMMON}"
        "${FW_INC}"
        "${FW_INC}/middleware"
        "${FW_INC}/serial_proto"
        "${FW_INC}/robotos_proto"
        "${FW_INC}/vendor/nanopb"
        "${FW_INC}/ui"
        "${WS_ROOT}/ui"
        "${WS_ROOT}/ports"
        "${BOARD_DIR}"
    REQUIRES esp_driver_gpio esp_driver_rmt esp_timer nvs_flash
             esp_driver_uart esp_driver_usb_serial_jtag
             esp_lcd esp_driver_spi esp_driver_ledc
             esp_driver_i2c esp_driver_i2s esp_adc
)

add_library(robotos_fw STATIC IMPORTED GLOBAL)
set_target_properties(robotos_fw PROPERTIES IMPORTED_LOCATION "${FW_LIB}")
target_link_libraries(${COMPONENT_LIB} INTERFACE robotos_fw m)

target_compile_definitions(${COMPONENT_LIB} PRIVATE RSP_LINK_USB_JTAG)
