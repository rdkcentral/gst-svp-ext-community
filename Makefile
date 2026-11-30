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
EXTRA_LDFLAGS = -lglib-2.0 -Wl,-rpath=../../,-rpath=./ -L./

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

ifeq ($(PLATFORM_SVP_PAYLOAD), TRUE)
OPTIONAL_SVP_LIBRARIES += $(SVP_PAYLOAD_LIB)
endif


.phony: lib clean

lib: $(LIBCOMSVPMETA_LIB) $(OPTIONAL_SVP_LIBRARIES)

#%.o: %.cpp
$(BUILD_DIR)/%.o: %.cpp
	@mkdir -p $(BUILD_DIR)
	@mkdir -p $(BUILD_DIR)/device
	@echo Compiling $<...
	$(CXX) -c $< $(CXXFLAGS) $(CXXFLAGS_GSTSVPEXT) -o $@

$(LIBCOMSVPMETA_LIB): $(OBJS)
	@echo Dynamic library creating $(OBJS) ...
	$(CXX) $(OBJS) $(EXTRA_LDFLAGS) $(EXTRA_LDFLAGS_GSTSVPEXT) -shared -fPIC -o $@

ifeq ($(PLATFORM_SVP_PAYLOAD), TRUE)
$(SVP_PAYLOAD_LIB): Makefile $(SVP_PAYLOAD_SOURCES) $(LIBCOMSVPMETA_LIB)
	@echo Compiling SVP payload plugin...
	@echo "SOURCES = $(SVP_PAYLOAD_SOURCES)"
	$(CXX) $(CXXFLAGS) -DPLATFORM_SVP_$(PLATFORM_SVP)=1 $(SVP_PAYLOAD_SOURCES)  $(EXTRA_LDFLAGS) $(EXTRA_LDFLAGS_GSTSVPPAY) -lgstbase-1.0 -lgstsvpext -shared -Wl,-soname,$(SVP_PAYLOAD_LIB) -o $(SVP_PAYLOAD_LIB)
endif

clean:
	@rm -rf $(LIBCOMSVPMETA_LIB)
ifeq ($(PLATFORM_SVP_PAYLOAD), TRUE)
	@rm -rf $(SVP_PAYLOAD_LIB)
endif

cleanall:
	@rm -rf $(LIBCOMSVPMETA_LIB) $(BUILD_DIR)
ifeq ($(PLATFORM_SVP_PAYLOAD), TRUE)
	@rm -rf $(SVP_PAYLOAD_LIB)
endif
