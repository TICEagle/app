NAME = CEagle
PROGRAM = CEAGLE
VERSION = 1.4.0
DESCRIPTION = "CEagle program registry"
ICON = icon.png
APPLICATION = YES
APPLICATION_DESCRIPTION = $(DESCRIPTION)
BSSHEAP_LOW = 0xD072C6

SERVER ?= http://ceagle.cc
APP_TOOLS ?= ../../CE_app_tools

EXTRA_CSOURCES = $(APP_TOOLS)/src/image.c $(APP_TOOLS)/src/install.c
EXTRA_ASMSOURCES = $(APP_TOOLS)/src/flash.s

CFLAGS = -Wall -Wextra -Oz -I$(APP_TOOLS)/src -DAPP_PROGRAM=\"$(PROGRAM)\" -DAPP_VERSION=\"$(VERSION)\" -DAPP_SERVER=\"$(SERVER)\"
ifdef CEAGLE_TEST
CFLAGS += -DCEAGLE_TEST
endif
LTOFLAGS = $(filter-out -I%,$(CFLAGS))
EXTRA_LDFLAGS += --no-warn-execstack
EXTRA_PRE_LDFLAGS += --no-warn-execstack

include $(shell cedev-config --makefile)

include $(APP_TOOLS)/app.mk
