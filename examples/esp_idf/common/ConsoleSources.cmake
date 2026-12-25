# Both applications own these sources. Registering them as repository component
# sources would also compile the example CLI for ordinary library consumers.
if(CONFIG_ESP_CONSOLE_USB_SERIAL_JTAG)
  set(console_source Dp8382xUsbConsole.cpp)
elseif(CONFIG_ESP_CONSOLE_UART_DEFAULT)
  set(console_source Dp8382xUartConsole.cpp)
else()
  message(FATAL_ERROR "Select primary UART0 (default pins) or USB Serial/JTAG for the example console")
endif()
target_sources(${COMPONENT_LIB} PRIVATE
  "${CMAKE_CURRENT_LIST_DIR}/../../common/Dp8382xCli.cpp"
  "${CMAKE_CURRENT_LIST_DIR}/Dp8382xConsolePump.cpp"
  "${CMAKE_CURRENT_LIST_DIR}/${console_source}")
