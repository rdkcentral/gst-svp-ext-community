#include <gst/gst.h>

static GstStaticCaps cenc_media_caps = GST_STATIC_CAPS(
        "application/x-cenc, "
        "original-media-type=(string)video/x-h264; "
        "application/x-cenc, "
        "original-media-type=(string)video/x-h265; "
        "video/x-h264;"
        "video/x-h265");

void cenc_typefind_function(GstTypeFind *tf, gpointer unused)
{
    GST_ERROR("cenc_typefind_function called");
    gst_type_find_suggest(tf, GST_TYPE_FIND_MAXIMUM, gst_static_caps_get(&cenc_media_caps));
}

