# Compile upstream libvterm separately so the application keeps -Wextra -Werror.
VTERM_DIR := $(dir $(lastword $(MAKEFILE_LIST)))libvterm
VTERM_INC := -I$(VTERM_DIR)/include
VTERM_SRC := $(wildcard $(VTERM_DIR)/src/*.c)
VTERM_OBJS := $(patsubst $(VTERM_DIR)/src/%.c,$(VTERM_OUT)/%.o,$(VTERM_SRC))
VTERM_HEADERS := $(wildcard $(VTERM_DIR)/include/*.h $(VTERM_DIR)/src/*.h $(VTERM_DIR)/src/*.inc $(VTERM_DIR)/src/encoding/*.inc)
$(VTERM_OUT)/%.o: $(VTERM_DIR)/src/%.c $(VTERM_HEADERS) Makefile $(VTERM_DIR)/../vterm.mk
	@mkdir -p $(@D)
	@$(CC) $(VTERM_FLAGS) -std=gnu11 -ffunction-sections $(VTERM_INC) -c $< -o $@
