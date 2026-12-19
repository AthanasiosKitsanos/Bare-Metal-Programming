# Per-object dissasembly: dis/<module>/<name>.dis from obj/<module>/<name>.o
$(DISM_DIR)/%.dis: $(OBJ_DIR)/%.o
	@mkdir -p $(@D)
	$(DISASM) $< > $@
