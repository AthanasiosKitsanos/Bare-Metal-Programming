# Terminal Output
$(OUTPUT_OBJ): $(OUTPUT_CPP) $(VGA_H) $(TERMINAL_H) $(IO_H) $(LOGGER_H)
	@mkdir -p $(@D)
	$(CC) $(COMPILE_FLAGS) -c $< -o $@

# Terminal Input
$(INPUT_OBJ): $(INPUT_CPP) $(INPUT_H)
	@mkdir -p $(@D)
	$(CC) $(COMPILE_FLAGS) -c $< -o $@