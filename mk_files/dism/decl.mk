#------------------Disassembly----------------------------
DIS_OBJ_FILES = $(MAIN_OBJ) $(IO_LIB_FILES) $(TERMINAL_LIB_FILES) $(DRIVERS_LIB_FILES)	\
	$(KERNEL_LIB_FILES) $(CPU_LIB_FILES) $(APP_LIB_FILES)

DIS_FILES = $(patsubst $(OBJ_DIR)/%.o,$(DISM_DIR)/%.dis,$(DIS_OBJ_FILES))
