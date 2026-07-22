# The following five lines of boilerplate have to be in your project's
# CMakeLists in this exact order for cmake to work correctly
cmake_minimum_required(VERSION 3.22)

# ESP32-C5 is the target in the ESP32 family that can operate a SoftAP with
# 802.11ax (HE) enabled.  An explicit -DIDF_TARGET still takes precedence.
if(NOT DEFINED IDF_TARGET)
    set(IDF_TARGET "esp32c5")
endif()

include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(he-ap)
