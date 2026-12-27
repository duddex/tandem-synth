add_library(tandem_core STATIC
    src/decimator.c
    src/envelope.c
    src/ladder.c
    src/oscillator.c
    src/params.c
    src/synth.c)

target_include_directories(tandem_core PUBLIC include)
set_target_properties(tandem_core PROPERTIES
    C_STANDARD 99
    C_STANDARD_REQUIRED ON
    POSITION_INDEPENDENT_CODE ON)

if(MSVC)
    target_compile_options(tandem_core PRIVATE /W4)
else()
    target_compile_options(tandem_core PRIVATE -Wall -Wextra -Wpedantic)
    target_link_libraries(tandem_core PUBLIC m)
endif()
