idf_component_register(SRCS "hooks.c" REQUIRES hal soc)
# keeps the hook although nothing in the bootloader calls it by a strong reference
target_link_libraries(${COMPONENT_LIB} INTERFACE "-u bootloader_hooks_include")
