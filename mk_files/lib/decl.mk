# ------------------------Library----------------------------

# Driver Library
DRIVERS_LIB_FILES := $(KEYBOARD_OBJ)
DRIVERS_A = $(LIB_DIR)/libdrivers.a
DRIVERS_LIB = -ldrivers

# Kernel Library
# LOGGER_OBJ
KERNEL_LIB_FILES = $(EXCEPTIONS_OBJ) $(IDT_ENTRY_OBJ) $(PIC_OBJ) $(PIT_OBJ) $(TIMER_OBJ) \
	$(MEMORY_E820_OBJ) $(MEMORY_PMM_OBJ)
KERNEL_A = $(LIB_DIR)/libkernel.a
KERNEL_LIB = -lkernel

# IO Library
IO_LIB_FILES := $(VGA_OBJ) $(CURSOR_OBJ)
IO_A = $(LIB_DIR)/libio.a
IO_LIB = -lio

#Terminal Library
#$(INPUT_OBJ) add it after
TERMINAL_LIB_FILES := $(OUTPUT_OBJ)
TERMINAL_A = $(LIB_DIR)/libterminal.a
TERMINAL_LIB = -lterminal

#CPU Library
CPU_LIB_FILES := $(CPU_FEATURES_OBJ) $(CPU_GDT_OBJ)
CPU_A = $(LIB_DIR)/libcpu.a
CPU_LIB = -lcpu

# App Libraries
APP_LIB_FILES = $(SHELL_OBJ)
APPS_A = $(LIB_DIR)/libapps.a
APPS_LIB = -lapps

#---------ALIAS FOR ALL LIBS---------------------------

LIBRARIES = $(IO_A) $(TERMINAL_A) $(DRIVERS_A) $(KERNEL_A) $(CPU_A) $(APPS_A)
LIB_FILES = $(KERNEL_LIB) $(DRIVERS_LIB) $(APPS_LIB) $(TERMINAL_LIB) $(IO_LIB) $(CPU_LIB)
LINK_LIBRARIES = -L$(LIB_DIR) $(LIB_FILES)
