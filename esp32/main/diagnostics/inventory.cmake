# Project a read-only display inventory. Never activate a hardware profile.
function(diagnostic_inventory target)
    set(profile "${CMAKE_CURRENT_FUNCTION_LIST_DIR}/../../../config/esp32_hardware.template.json")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${profile}")
    file(READ "${profile}" data)
    foreach(flag operational hardwareEnabled outputsEnabled motionAuthorized)
        string(JSON active GET "${data}" activation ${flag})
        if(active)
            message(FATAL_ERROR "Diagnostics needs an inhibited template")
        endif()
    endforeach()
    string(JSON board GET "${data}" board availability)
    string(JSON weight GET "${data}" devices weight availability)
    if(NOT board STREQUAL "confirmed" OR NOT weight STREQUAL "unavailable")
        message(FATAL_ERROR "Review changed hardware evidence before building diagnostics")
    endif()
    foreach(setting controller sda scl frequencyHz)
        string(JSON ${setting} GET "${data}" resources sharedBus ${setting})
    endforeach()
    string(JSON lcdAddress GET "${data}" devices lcd address7)
    if(NOT "${controller}/${sda}/${scl}/${frequencyHz}/${lcdAddress}" STREQUAL "0/17/18/100000/39")
        message(FATAL_ERROR "Review changed I2C wiring before building diagnostics")
    endif()
    file(CONFIGURE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/bus_settings.hpp" CONTENT
        "#pragma once
namespace diagnostics {
inline constexpr int controller = @controller@, sda = @sda@, scl = @scl@;
inline constexpr unsigned frequencyHz = @frequencyHz@, lcdAddress = @lcdAddress@;
}
" @ONLY)
    string(JSON servo GET "${data}" devices servo)
    string(JSON pin GET "${servo}" gpio PWM)
    string(JSON hz GET "${servo}" frequencyHz)
    string(JSON bits GET "${servo}" resolutionBits)
    foreach(position close center open)
        string(JSON pulseType TYPE "${servo}" pulseUs ${position})
        string(JSON ${position}Us GET "${servo}" pulseUs ${position})
        if(NOT pulseType STREQUAL "NUMBER" OR NOT "${${position}Us}" MATCHES "^[12][0-9][0-9][0-9]$")
            message(FATAL_ERROR "SG90 calibration requires integer microseconds")
        endif()
    endforeach()
    foreach(property mode timer channel)
        string(JSON ${property} GET "${data}" resources servoPwm ${property})
    endforeach()
    string(JSON owner GET "${servo}" owner)
    # Independent setpoints within the approved envelope. Never expand it automatically.
    if(NOT "${pin}/${hz}/${bits}" STREQUAL "4/50/14"
       OR closeUs LESS 1000 OR openUs GREATER 2000
       OR NOT closeUs LESS centerUs OR NOT centerUs LESS openUs
       OR NOT "${owner}/${mode}/${timer}/${channel}" STREQUAL "servoPwm/lowSpeed/0/0")
        message(FATAL_ERROR "Review SG90 pin, pulse limits and exclusive LEDC allocation")
    endif()
    file(CONFIGURE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/servo_settings.hpp" CONTENT
        "#pragma once
namespace diagnostics::sg90 {
inline constexpr unsigned gpio = @pin@, hz = @hz@, bits = @bits@;
inline constexpr unsigned closeUs = @closeUs@, centerUs = @centerUs@, openUs = @openUs@;
inline constexpr unsigned timer = @timer@, channel = @channel@;
}
" @ONLY)
    string(JSON motor GET "${data}" devices stepper)
    foreach(i RANGE 1 4)
        string(JSON pin${i} GET "${motor}" gpio IN${i})
    endforeach()
    foreach(key min max increment default)
        string(JSON ${key}Us GET "${motor}" intervalUs ${key})
    endforeach()
    string(JSON phases GET "${motor}" halfStepMasks)
    string(REGEX REPLACE "[^0-9,-]" "" masks "${phases}")
    if(NOT "${pin1},${pin2},${pin3},${pin4}" STREQUAL "5,6,7,8"
       OR NOT masks STREQUAL "1,3,2,6,4,12,8,9"
       OR NOT "${minUs}/${maxUs}/${incrementUs}/${defaultUs}" STREQUAL "1000/10000/250/1500")
        message(FATAL_ERROR "Review stepper diagnostics against the new hardware template")
    endif()
    file(CONFIGURE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/stepper_settings.hpp" CONTENT
        "#pragma once
namespace diagnostics::motor {
inline constexpr int pins[] = {@pin1@, @pin2@, @pin3@, @pin4@};
inline constexpr unsigned phases[] = {@masks@};
inline constexpr unsigned minUs = @minUs@, maxUs = @maxUs@;
inline constexpr unsigned incrementUs = @incrementUs@, defaultUs = @defaultUs@;
}
" @ONLY)
    set(rows "")
    set(pins "")
    foreach(signal sda scl)
        string(JSON pin GET "${data}" resources sharedBus ${signal})
        string(APPEND pins "    \"sharedBus.${signal} = GPIO ${pin}\",\n")
    endforeach()
    string(JSON count LENGTH "${data}" devices)
    math(EXPR last "${count} - 1")
    foreach(i RANGE ${last})
        string(JSON key MEMBER "${data}" devices ${i})
        string(JSON device GET "${data}" devices ${key})
        string(JSON enabled GET "${device}" enabled)
        string(JSON availability GET "${device}" availability)
        if(enabled OR NOT availability MATCHES "^(confirmed|unavailable|)$")
            message(FATAL_ERROR "Review diagnostic inventory for ${key}")
        endif()
        # Later owner evidence supersedes the frozen template's unknown digit status.
        if(key STREQUAL "digit")
            set(availability available)
        elseif(key STREQUAL "stepper" OR key STREQUAL "lcd" OR key STREQUAL "servo")
            # Historical operator evidence only. No presence probe at build time or startup.
            set(availability confirmed)
        elseif(key STREQUAL "distance")
            # Owner update: connections are being soldered. Keep the reserved bus and address.
            set(availability temporary)
        elseif(availability STREQUAL "")
            set(availability planned)
        endif()
        string(JSON model ERROR_VARIABLE missing GET "${device}" model)
        set(name "${key}")
        if(key STREQUAL "digit")
            set(name "seven-segment 5161AS")
        endif()
        if(model AND NOT missing)
            string(APPEND name " ${model}")
        endif()
        foreach(field driver sensor family expander)
            string(JSON extra ERROR_VARIABLE missing GET "${device}" ${field})
            if(NOT missing AND NOT (key STREQUAL "digit" AND field STREQUAL "family"))
                string(APPEND name " ${extra}")
            endif()
        endforeach()
        string(APPEND rows "    {\"${name}\", Availability::${availability}},\n")
        string(JSON n ERROR_VARIABLE missing LENGTH "${device}" gpio)
        if(NOT missing AND n GREATER 0)
            math(EXPR end "${n} - 1")
            foreach(j RANGE ${end})
                string(JSON signal MEMBER "${device}" gpio ${j})
                string(JSON pin GET "${device}" gpio ${signal})
                if(pin EQUAL 4 AND NOT key STREQUAL "servo")
                    message(FATAL_ERROR "GPIO4 belongs exclusively to the servo")
                endif()
                string(APPEND pins "    \"${key}.${signal} = GPIO ${pin}\",\n")
            endforeach()
        endif()
    endforeach()
    file(CONFIGURE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/inventory.inc"
        CONTENT "constexpr Component devices[] = {\n@rows@};\nconstexpr const char* pins[] = {\n@pins@};\n" @ONLY)
    target_include_directories(${target} PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")
endfunction()
