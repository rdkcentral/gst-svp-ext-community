/*
##
# Copyright 2023 Comcast Cable Communications Management, LLC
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
#
# SPDX-License-Identifier: Apache-2.0
#
##
*/

#ifndef __RDK_SVP_ALLOCATOR_H__
#define __RDK_SVP_ALLOCATOR_H__

#include <stdint.h>
#include <gst/gst.h>
//#include <gst/allocators/allocators.h>
#include <gst/gstallocator.h>


G_BEGIN_DECLS
#define GST_ALLOCATOR_RDK_SVP "rdk_svp_buffer"

#define GST_TYPE_RDK_SVP_ALLOCATOR              (gst_rdk_svp_allocator_get_type())
#define GST_IS_RDK_SVP_ALLOCATOR(obj)           (G_TYPE_CHECK_INSTANCE_TYPE ((obj), GST_TYPE_RDK_SVP_ALLOCATOR))
#define GST_IS_RDK_SVP_ALLOCATOR_CLASS(klass)   (G_TYPE_CHECK_CLASS_TYPE ((klass), GST_TYPE_RDK_SVP_ALLOCATOR))
#define GST_RDK_SVP_ALLOCATOR_GET_CLASS(obj)    (G_TYPE_INSTANCE_GET_CLASS ((obj), GST_TYPE_RDK_SVP_ALLOCATOR, RDK_SVPAllocatorClass))
#define GST_RDK_SVP_ALLOCATOR(obj)              (G_TYPE_CHECK_INSTANCE_CAST ((obj), GST_TYPE_RDK_SVP_ALLOCATOR, RDK_SVPAllocator))
#define GST_RDK_SVP_ALLOCATOR_CLASS(klass)      (G_TYPE_CHECK_CLASS_CAST ((klass), GST_TYPE_RDK_SVP_ALLOCATOR, RDK_SVPAllocatorClass))
#define GST_RDK_SVP_ALLOCATOR_CAST(obj)         ((RDK_SVPAllocator *)(obj))

typedef struct _RDK_SVPAllocator      RDK_SVPAllocator;
typedef struct _RDK_SVPAllocatorClass RDK_SVPAllocatorClass;

typedef enum {
  GST_RDK_MEMORY_FLAG_NONE = 0,
  GST_RDK_MEMORY_FLAG_KEEP_MAPPED = (1 << 0),
  GST_RDK_MEMORY_FLAG_MAP_PRIVATE = (1 << 1),
  GST_RDK_MEMORY_FLAG_DONT_CLOSE  = (1 << 2),
} GstRdkMemoryFlags;


// class MemoryPool;
// class Allocator;

#ifndef MemHandle
typedef void* MemHandle;
#define INVALID_HANDLE (MemHandle)0xFFFFFFFF // Invalid handle value
#endif
#ifndef GstFdMemoryFlags
typedef int GstFdMemoryFlags;
#endif

struct _RDK_SVPAllocator
{
  GstAllocator                          parent;

  void*                           memoryPool;

  void*                            allocator;

  bool                                  bDisposed;
  GMutex                                mutex;

  bool flushing;

  uint64_t allocation_count;
  uint64_t free_count;
  uint64_t last_free_count;
  uint64_t unconsumed_free_count;
  uint64_t pending_unconsumed_free_count;
  uint64_t last_log_count;
  uint64_t allocated_memory_size;
  uint64_t last_allocation_before_flush;
};

typedef struct _GstRdkMemory
{
    GstMemory               mem;      // Must be first

    RDK_SVPAllocator*       svpAllocator;
    gsize                   requestedSize;
    GstAllocationParams     params;
    gint                    mmapping_flags;
    gint                    mmap_count;

    gboolean                is_secure;
    MemHandle               handle;
    gpointer                data;
  
    gboolean                is_actual_allocation;

    gboolean                is_consumed;
    uint64_t                buffer_count;

    //GMutex                  lock;
} GstRdkMemory;

struct _RDK_SVPAllocatorClass
{
    GstAllocatorClass parent_class;
};

GST_API GType            gst_rdk_svp_allocator_get_type(void);
GST_API GstAllocator*    gst_rdk_svp_allocator_new(void);
// GST_API GstMemory*       gst_rdk_svp_allocator_alloc(GstAllocator * allocator, gsize size, GstFdMemoryFlags flags);
GST_API gboolean         gst_is_rdk_secure_memory(GstMemory *mem);

G_DEFINE_AUTOPTR_CLEANUP_FUNC(RDK_SVPAllocator, gst_object_unref)


/**
 * Get handle from RDK memory
 *
 * @param gmem: Memory in question, ownership of memory remains with caller
 * @param outHandle: handle to set
 *
 * @return true if successful, false otherwise
 */
gboolean gst_get_handle_from_rdk_memory(GstMemory * gmem, int64_t * outHandle);

/**
 * Mark an RDK Memory object as consumed
 * 
 * @param gmem Memory that is to be consumed
 */
void gst_consume_rdk_memory(GstMemory * gmem);

/**
 * Create RDK Memory from non-rdk memory
 *
 * @param allocator: RDK_SVPAllocator to use
 * @param inMem: memory to copy, ownership of memory remains with caller
 *
 * @return pointer to new RDKMemory object if successful, or, if inMem
 *         is already a RDKMemory instance then the inpot pointer is returned.
 *         Returns NULL on failure
 *         Ownership is transferred to caller
 */
GstMemory* gst_create_rdk_memory(GstAllocator* allocator, GstMemory * inMem);

/**
 * Create RDK Memory from platform specific memory handle
 * 
 * @param allocator: RDK_SVPAllocator to use
 * @param handle:    Platform specific handle to use
 * 
 * @return Pointer to new RDKMemory object if successful, or, null if unable
 *         to allocate. Ownership of the object is transferred to the caller.
*/
GstMemory* gst_create_rdk_memory_from_existing_handle(GstAllocator* allocator, const MemHandle handle);

/**
 * Query the amount of available memory for future allocations
 *
 * @param allocator: RDK_SVPAllocator to use
 * @param: freeSize Pointer to size for passing the value out
 *
 * @return True if successfully queried available memory, false otherwise
 */
gboolean gst_check_free_memory(GstAllocator* allocator, size_t * freeSize);

/**
 * Notify there a flush has started
 * 
 * @param allocator: RDK_SVPAllocatir to notify
 */
void gst_notify_flush(GstAllocator* allocator);

/**
 * Revoke this allocators underlying platform resources
 * 
 * After this call further allocations will not be backed by
 * system resources but may still succeed.
 * 
 * @param allocator: RDK_SVPAllocator to revoke
 */
void gst_revoke_allocator(GstAllocator* allocator);

G_END_DECLS

#endif /* __RDK_SVP_ALLOCATOR_H__ */
