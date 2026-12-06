#---------------------------------Kernel Library Rules-------------------------------------------------------------------------
# Drivers A
$(DRIVERS_A): $(DRIVERS_LIB_FILES)
	$(MAKE_LIB) $(DRIVERS_A) $(DRIVERS_LIB_FILES)

# Kernel A
$(KERNEL_A): $(KERNEL_LIB_FILES)
	$(MAKE_LIB) $(KERNEL_A) $(KERNEL_LIB_FILES)

# IO A
$(IO_A): $(IO_LIB_FILES)
	$(MAKE_LIB) $(IO_A) $(IO_LIB_FILES)

# Terminal A
$(TERMINAL_A): $(TERMINAL_LIB_FILES)
	$(MAKE_LIB) $(TERMINAL_A) $(TERMINAL_LIB_FILES)

# CPU A
$(CPU_A): $(CPU_LIB_FILES)
	$(MAKE_LIB) $(CPU_A) $(CPU_LIB_FILES)

# APP_A
$(APPS_A): $(APP_LIB_FILES)
	$(MAKE_LIB) $(APPS_A) $(APP_LIB_FILES)
