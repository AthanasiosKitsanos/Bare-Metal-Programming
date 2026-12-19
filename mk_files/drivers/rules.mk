# Keyboard
$(KEYBOARD_OBJ): $(KEYBOARD_CPP) $(KEYBOARD_H) $(IO_H)
	@mkdir -p $(@D)
	$(CC) $(COMPILE_FLAGS) $(INCLUDE_DRIVERS_FOLDER) -c $< -o $@