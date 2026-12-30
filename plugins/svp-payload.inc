SVP_PAYLOAD_LIB := libgstsvppay.so

SVP_PAYLOAD_SOURCES += \
    ./plugins/gst-svp-payload.cpp

SVP_PAYLOAD_OBJS := $(addsuffix .o, $(basename $(SVP_PAYLOAD_SOURCES)))

