CENC_PARSER_LIB := libgstcencparser.so

SRC_DIRS := ./plugins/cenc-parser
UTIL_DIRS := ./plugins/utils

# Add utils dir to include path
CXXFLAGS += -I$(UTIL_DIRS)
EXTRA_LDFLAGS := -Wl,--as-needed $(EXTRA_LDFLAGS)

CENC_PARSER_SOURCES := $(shell find $(SRC_DIRS) -name \*.cpp -or -name \*.c)
CENC_PARSER_SOURCES += $(shell find $(UTIL_DIRS) -name \*.cpp -or -name \*.c)

CENC_PARSER_OBJS := $(addsuffix .o, $(basename $(CENC_PARSER_SOURCES)))

