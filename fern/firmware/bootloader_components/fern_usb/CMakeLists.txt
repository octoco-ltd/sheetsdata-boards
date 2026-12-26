idf_component_register(SRCS "early.c" REQUIRES soc)
target_link_libraries(${COMPONENT_LIB} INTERFACE "-u bootloader_before_init")
