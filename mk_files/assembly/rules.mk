# Boot 1
$(BOOT_STAGE_1_OBJ): $(BOOT_STAGE_1) $(STAGE_2_SECTORS)
	@mkdir -p $(@D)
	$(AS) -I assembly/internal $< -o $@

# Boot 2
$(BOOT_STAGE_2_OBJ): $(BOOT_STAGE_2)
	@mkdir -p $(@D)
	$(C) -c $< -o $@

# Kerne Entry
$(KERNEL_ENTRY_OBJ): $(KENREL_ENTRY)
	@mkdir -p $(@D)
	$(AS) $< -o $@

# PM Entry
$(PM_ENTRY_OBJ): $(PM_ENTRY)
	@mkdir -p $(@D)
	$(AS) $< -o $@

# Loading Configuration
$(STAGE_2_SECTORS): $(CODE_32_BIN) $(KERNEL_BIN)
	size=$$(wc -c < $(CODE_32_BIN)); \
	size_k=$$(wc -c < $(KERNEL_BIN)); \
	total_size=$$(($$size + $$size_k)); \
	sectors=$$(( $$total_size / $(SECTOR_SIZE) )); \
	if [ $$sectors -gt 127 ]; then \
		echo "Stage_2_SECTORS - Total Sectors exceeded: $$sectors sectors (BIOS read limit exceeded)."; \
		exit 1; \
	fi; \
	printf '.set BOOT_STAGE_2_SECTORS, %s\n' "$$sectors" > $(STAGE_2_SECTORS)

# Common Interrupt Entry
$(INTERRUPT_ENTRY_OBJ): $(INTERRUPT_ENTRY_S)
	@mkdir -p $(@D)
	$(AS) $< -o $@

# Code 16
$(CODE_16_ELF): $(BOOT_STAGE_1_OBJ)
	@mkdir -p $(@D)
	$(LD) $(LINKING_FLAGS) -T $(CODE_16_LIKNER) -o $(CODE_16_ELF) $(BOOT_STAGE_1_OBJ)

$(CODE_16_BIN): $(CODE_16_ELF)
	@mkdir -p $(@D)
	$(OBJC) -O binary $(CODE_16_ELF) $(CODE_16_BIN)

# Code 32
$(KERNEL_ELF): $(KERNEL_ENTRY_OBJ) $(INTERRUPT_ENTRY_OBJ) $(CI_FILES_FOLDER) $(LIBRARIES) $(MAIN_OBJ)
	@mkdir -p $(@D)
	kernel_stack=$$(grep -v '^#' $(CALC_RESULT_FILE) | head -n 1) &&	\
	interrupt_stack=$$(grep -v '^#' $(CALC_RESULT_FILE) | tail -n 1);	\
	$(LD) $(LINKING_FLAGS) -T $(KERNEL_LINKING_FLAG) $(DEF_KERNEL_STACK)=$$kernel_stack $(DEF_INTERRUPT_STACK)=$$interrupt_stack -o $@ \
		$(INTERRUPT_ENTRY_OBJ) $(KERNEL_ENTRY_OBJ) $(MAIN_OBJ) \
		$(LINK_LIBRARIES)

$(KERNEL_DISASM): $(KERNEL_ELF)
	$(OBJDUMP) $< > $@

$(KERNEL_BIN): $(KERNEL_ELF) $(KERNEL_DISASM)
	@mkdir -p $(@D)
	$(OBJC) -O binary $< $@
	size=$$(wc -c < $@ ); \
	sectors=$$(( ($$size + $(SECTOR_SIZE) - 1) / $(SECTOR_SIZE) )); \
	padded_size=$$(( $$sectors * $(SECTOR_SIZE) )); \
	truncate -s $$padded_size $@

$(CODE_32_ELF): $(BOOT_STAGE_2_OBJ) $(PM_ENTRY_OBJ) $(KERNEL_ELF)
	@mkdir -p $(@D)
	$(LD) $(LINKING_FLAGS) -T $(CODE_32_LINKER) --just-symbols=$(KERNEL_ELF) -o $@ \
		$(BOOT_STAGE_2_OBJ) $(PM_ENTRY_OBJ)

$(CODE_32_DISASM): $(CODE_32_ELF)
	$(OBJDUMP) -d $< > $@

$(CODE_32_BIN): $(CODE_32_ELF) $(CODE_32_DISASM)
	@mkdir -p $(@D)
	$(OBJC) -O binary $< $@
	size=$$(wc -c < $@ ); \
	sectors=$$(( ($$size + $(SECTOR_SIZE) - 1) / $(SECTOR_SIZE) )); \
	padded_size=$$(( $$sectors * $(SECTOR_SIZE) )); \
	truncate -s $$padded_size $@

# Os Image
$(OS_IMAGE): $(CODE_16_BIN) $(CODE_32_BIN) $(KERNEL_BIN)
	@mkdir -p $(@D)
	cat $^ > $@
