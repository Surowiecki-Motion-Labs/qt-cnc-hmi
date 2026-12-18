set(HMI_TEST_TARGETS "")

function(add_hmi_test NAME SOURCE)
    add_executable(${NAME} ${SOURCE} ${ARGN})
    target_include_directories(${NAME} PRIVATE ${PROJECT_SOURCE_DIR})
    target_link_libraries(${NAME} PRIVATE
        Qt${QT_VERSION_MAJOR}::Core
        Qt${QT_VERSION_MAJOR}::Network
        Qt${QT_VERSION_MAJOR}::SerialPort
        Qt${QT_VERSION_MAJOR}::Test)
    if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        target_compile_options(${NAME} PRIVATE -Wall -Wextra)
    endif()
    add_test(NAME ${NAME} COMMAND ${NAME})
    list(APPEND HMI_TEST_TARGETS ${NAME})
endfunction()

add_hmi_test(test_cncprotocol test_cncprotocol.cpp ${PROJECT_SOURCE_DIR}/cncprotocol.cpp)
add_hmi_test(test_uistate test_uistate.cpp ${PROJECT_SOURCE_DIR}/uistate.cpp)
add_hmi_test(test_version test_version.cpp)
target_include_directories(test_version PRIVATE ${CMAKE_BINARY_DIR})
add_hmi_test(test_cmdscheduler test_cmdscheduler.cpp
    ${PROJECT_SOURCE_DIR}/cmdscheduler.cpp
    ${PROJECT_SOURCE_DIR}/cmdscheduler.h)
add_hmi_test(test_programstreamer test_programstreamer.cpp
    ${PROJECT_SOURCE_DIR}/programstreamer.cpp
    ${PROJECT_SOURCE_DIR}/programstreamer.h
    ${PROJECT_SOURCE_DIR}/cncprotocol.cpp)
add_hmi_test(test_streamthroughput test_streamthroughput.cpp
    ${PROJECT_SOURCE_DIR}/programstreamer.cpp
    ${PROJECT_SOURCE_DIR}/programstreamer.h
    ${PROJECT_SOURCE_DIR}/cncprotocol.cpp)
add_hmi_test(test_sim_streaming test_sim_streaming.cpp
    ${PROJECT_SOURCE_DIR}/programstreamer.cpp
    ${PROJECT_SOURCE_DIR}/programstreamer.h
    ${PROJECT_SOURCE_DIR}/cncprotocol.cpp)
add_hmi_test(test_connectionmonitor test_connectionmonitor.cpp
    ${PROJECT_SOURCE_DIR}/connectionmonitor.cpp
    ${PROJECT_SOURCE_DIR}/connectionmonitor.h)
add_hmi_test(test_settingsmigration test_settingsmigration.cpp
    ${PROJECT_SOURCE_DIR}/settingsmigration.cpp
    ${PROJECT_SOURCE_DIR}/settingsmigration.h)
add_hmi_test(test_hmitransport test_hmitransport.cpp
    ${PROJECT_SOURCE_DIR}/hmitransport.cpp
    ${PROJECT_SOURCE_DIR}/hmitransport.h)
add_hmi_test(test_sim_bridge test_sim_bridge.cpp
    ${PROJECT_SOURCE_DIR}/hmitransport.cpp
    ${PROJECT_SOURCE_DIR}/hmitransport.h)
