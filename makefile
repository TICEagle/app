NAME = CEAGLE
VERSION = 1.2.1
DESCRIPTION = "CEagle program registry"
ICON = icon.png
COMPRESSED = NO
ARCHIVED = YES
BSSHEAP_LOW = 0xD072C6

SERVER ?= http://ceagle.cc

CFLAGS = -Wall -Wextra -Oz -DAPP_NAME=\"$(NAME)\" -DAPP_VERSION=\"$(VERSION)\" -DAPP_SERVER=\"$(SERVER)\"
ifdef CEAGLE_TEST
CFLAGS += -DCEAGLE_TEST
endif
EXTRA_LDFLAGS += --no-warn-execstack
EXTRA_PRE_LDFLAGS += --no-warn-execstack

include $(shell cedev-config --makefile)
