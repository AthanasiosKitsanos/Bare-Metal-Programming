$(CI_DIR): $(BOOT_STAGE_2_OBJ) $(INTERRUPT_ENTRY_OBJ) $(PM_ENTRY_OBJ) $(MAIN_OBJ) $(LIBRARIES)
	@mkdir -p $@
	find $(OBJ_DIR) -name '*.ci' -exec mv -t $@ {} +