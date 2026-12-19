# Kernel Logger
$(LOGGER_OBJ): $(LOGGER_CPP) $(LOGGER_H) $(TERMINAL_H)
	@mkdir -p $(@D)
	$(CC) $(COMPILE_FLAGS) -c $< -o $@

# Kernel Assert
$(ASSERT_OBJ): $(ASSERT_CPP) $(ASSERT_H) $(LOGGER_H)
	@mkdir -p $(@D)
	$(CC) $(COMPILE_FLAGS) -c $< -o $@

# Kenrel IDT
$(IDT_ENTRY_OBJ): $(IDT_ENTRY_CPP) $(IDT_ENTRY_H)
	@mkdir -p $(@D)
	$(CC) $(COMPILE_FLAGS) -c $< -o $@

# Kernel Timer
$(TIMER_OBJ): $(TIMER_CPP) $(TIMER_H) $(LOGGER_H)
	@mkdir -p $(@D)
	$(CC) $(COMPILE_FLAGS) -c $< -o $@

# Kernel Exceptions
$(EXCEPTIONS_OBJ): $(EXCEPTIONS_CPP) $(EXCEPTIONS_H) $(LOGGER_H) $(IDT_ENTRY_H) $(INTERRUPT_FRAME_H) $(PIC_H) $(TIMER_H) $(PIT_H) $(KEYBOARD_H)
	@mkdir -p $(@D)
	$(CC) $(COMPILE_FLAGS) -c $< -o $@

# Kernel PIC
$(PIC_OBJ): $(PIC_CPP) $(PIC_H) $(IO_H)
	@mkdir -p $(@D)
	$(CC) $(COMPILE_FLAGS) -c $< -o $@

# Kernel PIT
$(PIT_OBJ): $(PIT_CPP) $(PIT_H) $(IO_H) $(LOGGER_H)
	@mkdir -p $(@D)
	$(CC) $(COMPILE_FLAGS) -c $< -o $@

#----------------------------Memory-------------------------------------------------------
# Memory E820
$(MEMORY_E820_OBJ): $(MEMORY_E820_CPP) $(MEMORY_E820_H)
	@mkdir -p $(@D)
	$(CC) $(COMPILE_FLAGS) -c $< -o $@

# PMM
$(MEMORY_PMM_OBJ): $(MEMORY_PMM_CPP) $(CPU_FEATURES_H) $(CMP_H) $(MEMORY_PMM_H) $(BUILTIN_H) $(MATH_H) $(SEQ_H)
	@mkdir -p $(@D)
	$(CC) $(COMPILE_FLAGS) -fomit-frame-pointer -c $< -o $@

# Heap
$(MEMORY_HEAP_OBJ): $(MEMORY_HEAP_CPP) $(MEMORY_HEAP_H)
	@mkdir -p $(@D)
	$(CC) $(COMPILE_FLAGS) -c $< -o $@