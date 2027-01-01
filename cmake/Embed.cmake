# files to byte-array headers
# exposes <sym>[] and <sym>_size
# text gets a trailing nul, not counted

if(CMAKE_SCRIPT_MODE_FILE)
    # script mode
    file(READ "${IN}" hex HEX)
    file(SIZE "${IN}" size)
    string(REGEX REPLACE "([0-9a-f][0-9a-f])" "0x\\1," bytes "${hex}")
    # wrap lines
    string(REGEX REPLACE "((0x..,){32})" "\\1\n" bytes "${bytes}")
    file(WRITE "${OUT}"
        "// generated from ${IN}; do not edit\n#pragma once\n#include <cstddef>\n"
        "inline constexpr unsigned char ${SYM}[] = {\n${bytes}0x00};\n"
        "inline constexpr std::size_t ${SYM}_size = ${size};\n")
    return()
endif()

set(WAKESIM_EMBED_SCRIPT ${CMAKE_CURRENT_LIST_FILE})

# wakesim_embed(<target> <file>...)
function(wakesim_embed target)
    set(outdir ${CMAKE_CURRENT_BINARY_DIR}/embed_${target})
    set(headers)
    foreach(src ${ARGN})
        get_filename_component(abs ${src} ABSOLUTE)
        get_filename_component(fname ${abs} NAME)
        string(MAKE_C_IDENTIFIER "embed_${fname}" sym)
        string(TOLOWER ${sym} sym)
        set(out ${outdir}/embed/${sym}.h)
        add_custom_command(
            OUTPUT ${out}
            COMMAND ${CMAKE_COMMAND} -DIN=${abs} -DOUT=${out} -DSYM=${sym} -P ${WAKESIM_EMBED_SCRIPT}
            DEPENDS ${abs} ${WAKESIM_EMBED_SCRIPT}
            COMMENT "embedding ${fname}"
            VERBATIM)
        list(APPEND headers ${out})
    endforeach()
    target_sources(${target} PRIVATE ${headers})
    target_include_directories(${target} PRIVATE ${outdir})
endfunction()
