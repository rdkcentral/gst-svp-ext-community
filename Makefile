##########################################################################
# If not stated otherwise in this file or this component's LICENSE
# file the following copyright and licenses apply:
#
# Copyright 2019 RDK Management
#
# Licensed under the Apache License, Version 2.0 (the "License");
# you may not use this file except in compliance with the License.
# You may obtain a copy of the License at
#
# http://www.apache.org/licenses/LICENSE-2.0
#
# Unless required by applicable law or agreed to in writing, software
# distributed under the License is distributed on an "AS IS" BASIS,
# WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
# See the License for the specific language governing permissions and
# limitations under the License.
##########################################################################
CXXFLAGS += -Wno-attributes -Wall -g -fpermissive -std=c++1y -fPIC -MMD
EXTRA_LDFLAGS = -lglib-2.0 -Wl,-rpath=../../,-rpath=./,-rpath=./gstreamer-1.0,-rpath=/usr/lib/gstreamer-1.0 -L./  

# Link to RDKPerf component
EXTRA_LDFLAGS += -lrdkperf -lperftool 

# Build directory
BUILD_DIR = ./build

# Common SVP Meta sources
SOURCES = \
	gst_svp_meta.cpp \
	gst_svp_performance.cpp \
	gst_svp_logging.cpp \
	gst_svp_scopedlock.cpp \
	gst_svp_secure_buffers_default.cpp \
	gst_svp_header.cpp

# SVP library name.  This needs to be before the include device/platform.inc and PLUGIN_INC_FILES.
LIBCOMSVPMETA_LIB=libgstsvpext.so

include device/platform.inc
# Include the plugin inc files
PLUGIN_INC_FILES := $(shell find ./plugins/ -name '*.inc' -print)
include $(PLUGIN_INC_FILES)

#OBJS=$(addsuffix .o, $(basename $(SOURCES)))
OBJS=$(addprefix build/, $(addsuffix .o, $(basename $(SOURCES))))
DEPS=$(addprefix build/, $(addsuffix .d, $(basename $(SOURCES))))

ifeq ($(PLATFORM_SVP_ALLOCATOR), TRUE)
LIBSVPALLOCATOR_LIB=libsvpmemallocator.so
ALLOCATOR_SRCS := $(shell find ./allocator -name \*.cpp -or -name \*.c)
ALLOCATOR_SRCS += $(PLATFORM_ALLOCATOR_SRCS)
ALLOCATOR_OBJS := $(addprefix build/, $(addsuffix .o, $(basename $(ALLOCATOR_SRCS))))
ALLOCATOR_DEPS := $(addprefix build/, $(addsuffix .d, $(basename $(ALLOCATOR_SRCS))))
EXTRA_LDFLAGS += -lsvpmemallocator
CXXFLAGS += -Iallocator/
OPTIONAL_SVP_LIBRARIES += $(LIBSVPALLOCATOR_LIB)
endif

ifeq ($(PLATFORM_SECURE_PARSER), TRUE)
OPTIONAL_SVP_LIBRARIES += $(SECURE_PARSER_LIB) $(SECURE_PARSER_H265_LIB)
endif

ifeq ($(PLATFORM_SVP_PAYLOAD), TRUE)
OPTIONAL_SVP_LIBRARIES += $(SVP_PAYLOAD_LIB)
endif

ifeq ($(PLATFORM_TEST_APP), TRUE)
TESTAPPBINARY=svp-lib-test-app
OPTIONAL_SVP_LIBRARIES += $(TESTAPPBINARY)
endif

ifeq ($(PLATFORM_CENC_PARSER), TRUE)
OPTIONAL_SVP_LIBRARIES += $(CENC_PARSER_LIB)
endif


.phony: lib clean

lib: $(LIBCOMSVPMETA_LIB) $(OPTIONAL_SVP_LIBRARIES)

ifeq ($(PLATFORM_TEST_APP), TRUE)
$(TESTAPPBINARY): test-app.cpp $(LIBCOMSVPMETA_LIB) $(LIBSVPALLOCATOR_LIB)
	@echo Compiling $<
	$(CXX) $< $(CXXFLAGS) $(EXTRA_LDFLAGS) -lsvpmemallocator -lgstsvpext -o $@
endif

#%.o: %.cpp
$(BUILD_DIR)/%.o: %.cpp
	@mkdir -p $(BUILD_DIR)
	@mkdir -p $(BUILD_DIR)/device
	@mkdir -p $(BUILD_DIR)/allocator
	@echo Compiling $<...
	$(CXX) -c $< $(CXXFLAGS) -o $@

-include ${DEPS}

$(LIBCOMSVPMETA_LIB): $(OBJS) $(LIBSVPALLOCATOR_LIB)
	@echo Dynamic library creating $(OBJS) ...
	$(CXX) $(OBJS) $(EXTRA_LDFLAGS)  -shared -fPIC -o $@

ifeq ($(PLATFORM_SVP_PAYLOAD), TRUE)
$(SVP_PAYLOAD_LIB): Makefile $(SVP_PAYLOAD_SOURCES) $(LIBCOMSVPMETA_LIB)
	@echo Compiling SVP payload plugin...
	@echo "SOURCES = $(SVP_PAYLOAD_SOURCES)"
	$(CXX) $(CXXFLAGS) -DPLATFORM_SVP_$(PLATFORM_SVP)=1 $(SVP_PAYLOAD_SOURCES)  $(EXTRA_LDFLAGS) -lgstbase-1.0 -lgstsvpext -shared -Wl,-soname,$(SVP_PAYLOAD_LIB) -o $(SVP_PAYLOAD_LIB)
endif

ifeq ($(PLATFORM_CENC_PARSER), TRUE)
$(CENC_PARSER_LIB): Makefile $(CENC_PARSER_SOURCES) $(LIBCOMSVPMETA_LIB)
	@echo Compiling secure parser plugin...
	@echo "SOURCES = $(CENC_PARSER_SOURCES)"
	$(CXX) $(CXXFLAGS) -DPLATFORM_SVP_$(PLATFORM_SVP)=1 $(CENC_PARSER_SOURCES)  $(EXTRA_LDFLAGS) -lgstbase-1.0 -lgstsvpext -shared -Wl,-soname,$(CENC_PARSER_LIB) -o $(CENC_PARSER_LIB)  

endif

ifeq ($(PLATFORM_SVP_ALLOCATOR), TRUE)
$(LIBSVPALLOCATOR_LIB): $(ALLOCATOR_OBJS)
	$(CXX) $(CXXFLAGS) $(ALLOCATOR_OBJS) -DPLATFORM_SVP_$(PLATFORM_SVP)=1  $(EXTRA_LDFLAGS) -lgstallocators-1.0 -shared -Wl,-soname,$(LIBSVPALLOCATOR_LIB) -o $(LIBSVPALLOCATOR_LIB)

-include ${ALLOCATOR_DEPS}
endif

clean:
	@rm -rf $(LIBCOMSVPMETA_LIB)
ifeq ($(PLATFORM_SVP_PAYLOAD), TRUE)
	@rm -rf $(SVP_PAYLOAD_LIB)
endif
ifeq ($(PLATFORM_CENC_PARSER), TRUE)
	@rm -rf $(CENC_PARSER_LIB)
endif

cleanall:
	@rm -rf $(LIBCOMSVPMETA_LIB) $(BUILD_DIR)
ifeq ($(PLATFORM_SVP_PAYLOAD), TRUE)
	@rm -rf $(SVP_PAYLOAD_LIB)
endif
ifeq ($(PLATFORM_CENC_PARSER), TRUE)
	@rm -rf $(CENC_PARSER_LIB)
endif
ifeq ($(PLATFORM_SVP_ALLOCATOR), TRUE)
	@rm -rf $(LIBSVPALLOCATOR_LIB) $(ALLOCATOR_OBJS)
endif
ifeq ($(PLATFORM_TEST_APP), TRUE)
	@rm -rf $(TESTAPPBINARY)
endif


