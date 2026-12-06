include_guard()

function(CoreAddCompileOptionsTo Target)
    if (MSVC)
        target_compile_options(${Target} PRIVATE
            "/wd4005"            # disable: macro redefinition (closest to -Wno-comment, MSVC warns differently)
            "/wd4101"            # disable: unused variable (-Wno-unused-variable)
            "/wd4100"            # disable: unused parameter (-Wno-unused-parameter)
            "/we4715"            # treat "not all control paths return a value" as error (-Werror=return-type)

            # Debug config
            "$<$<CONFIG:Debug>:/Od>"
            "$<$<CONFIG:Debug>:/Ob0>"
            "$<$<CONFIG:Debug>:/Oy->"

            # Release config
            "$<$<CONFIG:Release>:/O2>"
            # "$<$<CONFIG:Release>:/fp:fast>"
        )

        target_compile_definitions(${Target} PUBLIC NOMINMAX)
    elseif (CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(${Target} PRIVATE
            "-Wall"
            "-Wextra"
            "-Wno-comment"
            # "-Werror"
            # "-Wno-error=unused-variable"
            # "-Wno-error=unused-but-set-variable"
            "-Wno-unused-variable"
            "-Wno-unused-parameter"
            "-Wno-unused-but-set-variable"
            "-Werror=return-type"

            # Debug config
            "$<$<CONFIG:Debug>:-g>"
            "$<$<CONFIG:Debug>:-gdwarf-5>"
            "$<$<CONFIG:Debug>:-O0>"
            "$<$<CONFIG:Debug>:-fno-omit-frame-pointer>"
            "$<$<CONFIG:Debug>:-fno-optimize-sibling-calls>"

            "$<$<AND:$<CONFIG:Debug>,$<CXX_COMPILER_ID:Clang>>:-fstandalone-debug>"

            # Release config
            "$<$<CONFIG:Release>:-O3>"
            # "$<$<CONFIG:Release>:-ffast-math>"
        )

        # Clang embeds header mtimes in a PCH, so ccache cannot reuse one (nor any translation unit
        # compiled against it) after a checkout or JRM re-writes an unchanged header. ccache needs
        # timestamp-free Clang PCHs: https://ccache.dev/manual/latest.html#_precompiled_headers
        if (CMAKE_CXX_COMPILER_LAUNCHER MATCHES "ccache")
            target_compile_options(${Target} PRIVATE
                "$<$<CXX_COMPILER_ID:Clang>:SHELL:-Xclang -fno-pch-timestamp>"
            )
        endif ()
    endif ()
endfunction()
