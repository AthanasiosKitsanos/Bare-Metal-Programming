#-----------------------------Input_Output----------------------------------------
VGA_TEMPLATES := io/internal/vga_templates.h
VGA_TYPES := io/internal/vga_types.h

VGA_H := io/vga_text_buffer.h
VGA_CPP := io/vga_text_buffer.cpp
VGA_OBJ := $(OBJ_DIR)/io/vga_text_buffer.o

CURSOR_H := io/hardware_cursor.h
CURSOR_CPP := io/hardware_cursor.cpp
CURSOR_OBJ := $(OBJ_DIR)/io/hardware_cursor.o
