#CPU FEATURES
$(CPU_FEATURES_OBJ): $(CPU_FEATURES_CPP) $(CPU_FEATURES_H)
	@mkdir -p $(@D)
	$(CC) $(COMPILE_FLAGS) -c $< -o $@

#CPU GDT
$(CPU_GDT_OBJ): $(CPU_GDT_CPP) $(CPU_GDT_CPP)
	@mkdir -p $(@D)
	$(CC) $(COMPILE_FLAGS) -c $< -o $@ 