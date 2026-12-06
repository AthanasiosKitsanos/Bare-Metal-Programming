# Per-object dissasembly: dis/<module>/<name>.dis from obj/<module>/<name>.o
dism/%.dis: obj/%.o
	mkdir -p $(dir $@)
	$(DISASM) $< > $@
