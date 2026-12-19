# VGA cursor
$(CURSOR_OBJ): $(CURSOR_CPP) $(CURSOR_H) $(IO_H)
	@mkdir -p $(@D)
	$(CC) $(COMPILE_FLAGS) -c $< -o $@

# VGA Buffer
$(VGA_OBJ): $(VGA_CPP) $(VGA_H) $(CPU_FEATURES_H) $(CURSOR_H) $(BUILTIN_H) $(VGA_TEMPLATES) $(VGA_TYPES)
	@mkdir -p $(@D)
	$(CC) $(COMPILE_FLAGS) -c $< -o $@
