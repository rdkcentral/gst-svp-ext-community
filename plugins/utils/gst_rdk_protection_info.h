// Header file: gst_rdk_protection_info.h
#ifndef GST_RDK_PROTECTION_INFO_H
#define GST_RDK_PROTECTION_INFO_H

#include <gst/gst.h>

G_BEGIN_DECLS

typedef struct _ProtectionInfo
{
    guint           ivSize;
    guint           subSampleCount;
    const gchar*    cipherMode;
    GstBuffer*      iv;
    GstBuffer*      keyId;
    GstBuffer*      subSampleMap;
} ProtectionInfo;

void        log_subsample_map(GstBuffer* subsampleMap, guint subSampleCount);
void        log_iv(GstBuffer* iv, guint ivSize);

void        release_protection_info(ProtectionInfo* info);
gboolean    parse_protection_info(GstStructure* protectionInfo, ProtectionInfo* info);
gboolean    get_subsample_info(ProtectionInfo* info, guint index, guint16* clearSize, guint32* encryptedSize);
gboolean    edit_subsample_map(ProtectionInfo* info, guint index, guint16 clearSize, guint32 encryptedSize);

G_END_DECLS

#endif // GST_RDK_PROTECTION_INFO_H