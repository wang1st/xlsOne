# Run after relocation and before signing. Installed binaries, including dlopen
# runtimes, determine the app's actual minimum supported OS version.
if(NOT XLSONE_INSTALLED_BUNDLE)
    message(FATAL_ERROR "Missing installed bundle path")
endif()
set(XLSONE_REQUIRED_MACOS "12.0")
file(GLOB_RECURSE XLSONE_RUNTIME_BINARIES
    "${XLSONE_INSTALLED_BUNDLE}/Contents/Frameworks/*.dylib")
list(APPEND XLSONE_RUNTIME_BINARIES
    "${XLSONE_INSTALLED_BUNDLE}/Contents/MacOS/xlsOne")
foreach(binary IN LISTS XLSONE_RUNTIME_BINARIES)
    execute_process(COMMAND otool -l "${binary}"
        RESULT_VARIABLE result OUTPUT_VARIABLE commands)
    if(NOT result EQUAL 0)
        message(FATAL_ERROR "Unable to inspect runtime minimum: ${binary}")
    endif()
    string(REGEX MATCHALL "minos[ \t]+[0-9.]+" minimums "${commands}")
    foreach(minimum IN LISTS minimums)
        string(REGEX REPLACE "minos[ \t]+" "" minimum "${minimum}")
        if(minimum VERSION_GREATER XLSONE_REQUIRED_MACOS)
            set(XLSONE_REQUIRED_MACOS "${minimum}")
        endif()
    endforeach()
endforeach()
execute_process(COMMAND /usr/libexec/PlistBuddy
    -c "Set :LSMinimumSystemVersion ${XLSONE_REQUIRED_MACOS}"
    "${XLSONE_INSTALLED_BUNDLE}/Contents/Info.plist"
    RESULT_VARIABLE result)
if(NOT result EQUAL 0)
    message(FATAL_ERROR "Unable to update the bundle minimum macOS version")
endif()
message(STATUS "Bundle runtime requires macOS ${XLSONE_REQUIRED_MACOS} or later")
