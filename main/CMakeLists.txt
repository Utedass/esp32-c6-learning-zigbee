idf_component_register(
    SRCS 
    "blink_example_main.c"
    "modules/modLED.c"
    "modules/modZigbee.c"
    "modules/modStates.c"
    "modules/modButtons.c"
    "utils/ggZigbeeUtil.c"

    INCLUDE_DIRS
    "."
    "modules"
    "utils"
)