#---------------------------------Kernel Library Rules-------------------------------------------------------------------------
# Drivers A
$(DRIVERS_A): $(DRIVERS_LIB_FILES)
	@mkdir -p $(@D)
	@rm -f $@
	$(MAKE_LIB) $@ $^

# Kernel A
$(KERNEL_A): $(KERNEL_LIB_FILES)
	@mkdir -p $(@D)
	@rm -f $@
	$(MAKE_LIB) $@ $^

# IO A
$(IO_A): $(IO_LIB_FILES)
	@mkdir -p $(@D)
	@rm -f $@
	$(MAKE_LIB) $@ $^

# Terminal A
$(TERMINAL_A): $(TERMINAL_LIB_FILES)
	@mkdir -p $(@D)
	@rm -f $@
	$(MAKE_LIB) $@ $^

# CPU A
$(CPU_A): $(CPU_LIB_FILES)
	@mkdir -p $(@D)
	@rm -f $@
	$(MAKE_LIB) $@ $^

# APP_A
$(APPS_A): $(APP_LIB_FILES)
	@mkdir -p $(@D)
	@rm -f $@
	$(MAKE_LIB) $@ $^
