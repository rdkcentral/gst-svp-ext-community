#include <stdio.h>
#include <gst/gst.h>
#include <gst/gstbin.h>

#include "cenc_transform.h"
#include "cenc_parser.h"
#include "cenc_typefind.h"

#define RANK_BOOSTER 200
#define CENC_TYPEFINDER_PRIORITY    GST_RANK_PRIMARY + RANK_BOOSTER
#define CENC_PARSER_PRIORITY        GST_RANK_PRIMARY + RANK_BOOSTER
#define CENC_TRANSFORM_PRIORITY     GST_RANK_PRIMARY + RANK_BOOSTER

#define CENC_PARSER_NAME "cencparser"
#define CENC_PARSER_DESCRIPTION "Cenc Data Parser"

/* Plugin initialization function */
static gboolean plugin_init(GstPlugin* plugin)
{
    /* Register CencDataParser */
    if (!gst_element_register(plugin,
                              "cencparser",
                              CENC_PARSER_PRIORITY,
                              GST_TYPE_CENC_DATA_PARSER)) {
        GST_ERROR("Failed to register cenc parser\n");
        return FALSE;
    } else {
        GST_WARNING("cenc parser registered successfully\n");
    }

    /* Register CencDataParser */
    if (!gst_element_register(plugin,
                              "cenc_transform",
                              CENC_TRANSFORM_PRIORITY,
                              CENC_TYPE_TRANSFORM)) {
        GST_ERROR("Failed to register cenc capsfilter\n");
        return FALSE;
    } else {
        GST_WARNING("cenc capsfilter registered successfully\n");
    }

    static const char* extensions = "application/x-cenc; video/x-h264; video/x-h265";
    /* Register TypeFinder */
    if (!gst_type_find_register(plugin,
                                "cenc_typefinder", // name
                                CENC_TYPEFINDER_PRIORITY, // rank
                                cenc_typefind_function, // typefind function
                                extensions, // extensions
                                NULL, // possible_caps
                                NULL, // user data
                                NULL)) { // data_notify callback
        GST_ERROR("Failed to register TypeFinder\n");
        return FALSE;
    } else {
        GST_WARNING("TypeFinder registered successfully\n");
    }

    return TRUE;
}

#define PACKAGE_ORIGIN "https://rdkcentral.com"
#define PACKAGE "rdk-cenc-parser"

GST_PLUGIN_DEFINE(
    GST_VERSION_MAJOR,
    GST_VERSION_MINOR,
    cencparser, // Plugin name
    "GstBin that Parses encrypted/clear H.264 and H.265 streams", // Description
    plugin_init, // Plugin initialization function
    "1.0",
    "Apache-2.0",
    PACKAGE,
    PACKAGE_ORIGIN)

