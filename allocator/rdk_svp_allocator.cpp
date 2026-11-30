/**
 * @file rdk_svp_allocator.cpp
 * @brief Implementation of the RDK Buffer Allocator.
 *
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
 * @copyright Copyright (c) 2023 Comcast Cable Communications Management, LLC
 * @license Licensed under the Apache License, Version 2.0. See the LICENSE file for details.
 */

#ifdef HAVE_CONFIG_H
#include "config.h"
#endif

#ifdef HAVE_UNISTD_H
#include <unistd.h>
#endif

#include <cinttypes>

#include "rdk_svp_allocator.h"

#include "allocators.h"
#include "memory_pool.h"

#include "rdk_perf.h"
#include "gst_svp_logging.h"
#include "gst_svp_meta_private.h"

#include "mi_common.h"
#include "mi_dev_svp.h"     // TODO need to remove in RDKEMW-2363


// This define is used to allocate memory locally instead of using Platform SVP allocator.
// #define LOCAL_ALLOC 1


// prototypes for the RDK Buffer Allocator class
static void         gst_rdk_svp_allocator_finalize(GObject *object);
static void         gst_rdk_svp_allocator_dispose(GObject *object);
static GstMemory*   gst_rdk_mem_alloc (GstAllocator * allocator, gsize size, GstAllocationParams * params);
static GstMemory*   gst_rdk_mem_alloc_no_lock (GstAllocator * allocator, gsize size, GstAllocationParams * params);
static void         gst_rdk_mem_free (GstAllocator * allocator, GstMemory * gmem);
static gpointer     gst_rdk_mem_map (GstMemory * gmem, gsize maxsize, GstMapFlags flags);
static void         gst_rdk_mem_unmap (GstMemory * gmem);
static GstMemory*   gst_rdk_mem_share (GstMemory * gmem, gssize offset, gssize size);
static GstMemory*   gst_rdk_mem_copy (GstMemory * gmem, gssize offset, gssize size);
static gboolean     gst_rdk_mem_is_span (GstRdkMemory * mem1, GstRdkMemory * mem2, gsize * offset);
static gboolean gst_check_free_memory_no_lock(GstAllocator* allocator, size_t * freeSize);

GST_DEBUG_CATEGORY_STATIC (gst_rdk_allocator_debug);
#define GST_CAT_DEFAULT gst_rdk_allocator_debug

#if 0
#define DEBUG_INIT \
  GST_DEBUG_CATEGORY_INIT (gst_rdk_allocator_debug_category, "rdkallocator", 0, \
      "Debug category for the RDK Buffer Allocator");
#endif


static GstAllocatorClass *parent_class = NULL;
G_DEFINE_TYPE (RDK_SVPAllocator, gst_rdk_svp_allocator, GST_TYPE_ALLOCATOR);


#if 0
/**
 * @brief Returns the aligned size of a memory block.
 *
 * This function is called to return the aligned size of a memory block.
 *
 * @param size The size of the memory block.
 * @return The aligned size of the memory block.
 */
static uint32_t get_aligned_size(uint32_t size)
{
    static uint32_t byteAllignment = alignof(max_align_t);

    RDKPerf perf(__FUNCTION__);

    uint32_t alignedSize = size;
    if(size % byteAllignment) {
        alignedSize = size + (byteAllignment - (size % byteAllignment));
        //LOG(eTrace, "Aligned size %lu -> %lu", size, alignedSize);
    }

    return alignedSize;
}
#endif

#define LOG_INTERVAL_COUNT 1000  // Number of allocations + frees before logging stats

static void log_allocator_statistics_if_required(RDK_SVPAllocator * allocator, const bool force)
{
    if (!allocator)
    {
        return;
    }

    const uint64_t operation_count_since_last_log =
        allocator->allocation_count + allocator->free_count - allocator->last_log_count;

    if (allocator->pending_unconsumed_free_count > 0)
    {
        allocator->unconsumed_free_count += allocator->pending_unconsumed_free_count;
        allocator->pending_unconsumed_free_count = 0;
    }

    if (operation_count_since_last_log >= LOG_INTERVAL_COUNT || force)
    {
        size_t freeMemory = 0;
        if (!gst_check_free_memory_no_lock((GstAllocator*) allocator, &freeMemory))
        {
            LOG(eWarning, "Check free memory failed - cannot include in report\n");
        }

        LOG(eWarning, "*** RDK SVP allocator statistics:***\n");
        LOG(eWarning, "Total allocations: %" PRIu64 "\n", allocator->allocation_count);
        LOG(eWarning, "Total Frees: %" PRIu64 "\n", allocator->free_count);
        LOG(eWarning, "Total Buffers inflight:%" PRIu64 "\n", allocator->allocation_count - allocator->free_count);
        LOG(eWarning, "Total Unused buffers (not including flushed): %" PRIu64 "\n", allocator->unconsumed_free_count);
        LOG(eWarning, "Total Free SVP Memory: %zu\n", freeMemory);
        LOG(eWarning, "Total current SVP memory usage: %" PRIu64 "\n", allocator->allocated_memory_size);

        allocator->last_log_count = allocator->allocation_count + allocator->free_count;
    }
}

/**
 * @brief Initializes the RDK Buffer Allocator class.
 *
 * This function is called to initialize the RDK Buffer Allocator class.
 *
 * @param klass The RDK_SVPAllocatorClass object.
 */
static void gst_rdk_svp_allocator_class_init (RDK_SVPAllocatorClass * klass)
{
    GObjectClass *gobject_class;
    GstAllocatorClass *allocator_class;

    RDKPerf perf(__FUNCTION__);

    allocator_class = (GstAllocatorClass *) klass;
    gobject_class  = G_OBJECT_CLASS(klass);

    gobject_class->finalize         = GST_DEBUG_FUNCPTR(gst_rdk_svp_allocator_finalize);
    gobject_class->dispose          = GST_DEBUG_FUNCPTR(gst_rdk_svp_allocator_dispose);
    allocator_class->alloc          = GST_DEBUG_FUNCPTR(gst_rdk_mem_alloc);
    allocator_class->free           = GST_DEBUG_FUNCPTR(gst_rdk_mem_free);

    // Global.
    parent_class = (GstAllocatorClass*)g_type_class_peek_parent(klass);

    GST_DEBUG_CATEGORY_INIT (gst_rdk_allocator_debug, "rdk_allocator", 0, "GstRdkMemory and RDK_SVPAllocator");
}

/**
 * @brief Initializes a RDK Buffer Allocator object.
 *
 * This function is called to initialize a RDK Buffer Allocator object.
 *
 * @param allocator The RDK_SVPAllocator object.
 */
static void gst_rdk_svp_allocator_init (RDK_SVPAllocator * allocator)
{
    GstAllocator *alloc = GST_ALLOCATOR_CAST (allocator);

    RDKPerf perf(__FUNCTION__);

    alloc->mem_type = GST_ALLOCATOR_RDK_SVP;

    alloc->mem_map              = (GstMemoryMapFunction)    gst_rdk_mem_map;
    alloc->mem_unmap            = (GstMemoryUnmapFunction)  gst_rdk_mem_unmap;
    alloc->mem_share            = (GstMemoryShareFunction)  gst_rdk_mem_share;
    alloc->mem_copy             = (GstMemoryCopyFunction)   gst_rdk_mem_copy;
    alloc->mem_is_span          = (GstMemoryIsSpanFunction) gst_rdk_mem_is_span;

    GST_OBJECT_FLAG_SET (allocator, GST_ALLOCATOR_FLAG_CUSTOM_ALLOC);

    allocator->bDisposed = false;

    g_mutex_init(&allocator->mutex);

    // Initialize the GstMemory object pool
    allocator->memoryPool = new MemoryPool(100);

    allocator->flushing = false;
    allocator->allocation_count = 0;
    allocator->free_count = 0;
    allocator->last_free_count = 0;
    allocator->unconsumed_free_count = 0;
    allocator->pending_unconsumed_free_count = 0;
    allocator->last_log_count = 0;
    allocator->allocated_memory_size = 0;
    allocator->last_allocation_before_flush = 0;

    allocator->allocator = gst_svp_ext_create_platform_allocator();

}

/**
 * @brief Finalizes the RDK Buffer Allocator object.
 *
 * This function is called when the RDK Buffer Allocator object is being finalized.
 * It releases any resources held by the object.
 *
 * @param object The GObject to finalize.
 */
static void gst_rdk_svp_allocator_finalize(GObject *object)
{
    RDK_SVPAllocator *self = GST_RDK_SVP_ALLOCATOR(object);

    RDKPerf perf(__FUNCTION__);

    if(!self->bDisposed) {
        // Perform object cleanup
        gst_rdk_svp_allocator_dispose(object);
    }

    G_OBJECT_CLASS(parent_class)->finalize(object);
}

/**
 * @brief Disposes the RDK Buffer Allocator object.
 *
 * This function is called when the RDK Buffer Allocator object is being disposed.
 * It releases any resources held by the object.
 *
 * @param object The GObject to dispose.
 */
static void gst_rdk_svp_allocator_dispose(GObject *object)
{
    RDK_SVPAllocator *self = GST_RDK_SVP_ALLOCATOR(object);

    RDKPerf perf(__FUNCTION__);

    if(self->allocator != NULL) {
        delete ((Allocator*)self->allocator);
    }

    if(self->memoryPool != NULL) {
        delete ((MemoryPool*)self->memoryPool);
        self->memoryPool = NULL;
    }

    self->bDisposed = true;

    g_mutex_clear(&self->mutex);

    G_OBJECT_CLASS(parent_class)->dispose(object);
}

/**
 * @brief Allocates memory using the RDK Buffer Allocator.
 *
 * This function is called to allocate memory using the RDK Buffer Allocator.
 * It returns a GstMemory object representing the allocated memory.
 *
 * @param allocator The GstAllocator object.
 * @param size The size of the memory to allocate.
 * @param params The allocation parameters.
 * @return A GstMemory object representing the allocated memory.
 */
static GstMemory* gst_rdk_mem_alloc_no_lock(GstAllocator * allocator, gsize size, GstAllocationParams * params)
{
    RDK_SVPAllocator *self        = GST_RDK_SVP_ALLOCATOR(allocator);
    GstRdkMemory* retVal            = NULL;

    RDKPerf perf(__FUNCTION__);

    //LOG(eTrace, "size = %lu", size);

    if (self->flushing)
    {
        LOG(eTrace, "First allocation after flush\n");
        self->flushing = false;
    }

    GstAllocationParams base_params = { GST_MEMORY_FLAG_PHYSICALLY_CONTIGUOUS, 0, 0, 0 };

    if(params == NULL) {
        params = &base_params;
        LOG(eTrace, "Overriding params with base_params");
    }

    gsize totalSize   = params->align + params->prefix + size + params->padding;

    retVal = ((MemoryPool*)self->memoryPool)->allocate();
    if(retVal == NULL) {
        LOG(eError, "Failed to allocate memory block in memory pool");
        return NULL;
    }

    if(retVal != NULL) {
        // Initialize the GstMemory object.
        gst_memory_init(GST_MEMORY_CAST (retVal),
                        (GstMemoryFlags)0,
                        allocator,
                        NULL,   //parent
                        totalSize,
                        params->align,
                        0,  // offset
                        size);

        retVal->svpAllocator = self;
        retVal->requestedSize   = size;
        retVal->is_consumed = false;
        retVal->buffer_count = ++self->allocation_count;
        retVal->is_actual_allocation = true;

        //g_mutex_init(&retVal->lock);

        ((Allocator*)self->allocator)->alloc(retVal, totalSize);

    }
    else {
        LOG(eError, "Out of Memory!!!!");
    }

    self->allocated_memory_size += retVal->requestedSize;

    log_allocator_statistics_if_required(self, false);

    return (GstMemory*)retVal;
}

static GstMemory* gst_rdk_mem_alloc(GstAllocator * allocator, gsize size, GstAllocationParams * params)
{
    RDK_SVPAllocator *self        = GST_RDK_SVP_ALLOCATOR(allocator);
    GstRdkMemory* retVal            = NULL;

    RDKPerf perf(__FUNCTION__);

    g_mutex_lock(&self->mutex);
    GstMemory * ret = gst_rdk_mem_alloc_no_lock(allocator, size, params);
    g_mutex_unlock(&self->mutex);

    return ret;
}

/**
 * @brief Frees memory allocated by the RDK Buffer Allocator.
 *
 * This function is called to free memory allocated by the RDK Buffer Allocator.
 *
 * @param allocator The GstAllocator object.
 * @param gmem The GstMemory object to free.
 */
static void gst_rdk_mem_free (GstAllocator * allocator, GstMemory * gmem)
{
    RDK_SVPAllocator *self      = GST_RDK_SVP_ALLOCATOR(allocator);
    GstRdkMemory *mem           = (GstRdkMemory *)gmem;

    RDKPerf perf(__FUNCTION__);

    g_mutex_lock(&self->mutex);

    if (mem->is_actual_allocation &&!mem->is_consumed && !self->flushing && mem->buffer_count > self->last_allocation_before_flush)
    {
        LOG(eTrace, "Freeing memory that was not consumed!! last allocation before flush: %" PRIu64 ", this buffer count %" PRIu64 "\n", self->last_allocation_before_flush, mem->buffer_count);
        /*
            Don't immediately commit to the unconsumed free count as this
            may be due to a flush moving through the pipeline. Instead wait till
            there is an allocation (which should not occur during a flush).
        */
        self->pending_unconsumed_free_count++;
    }

    self->free_count++;

    if (mem->buffer_count != self->last_free_count + 1)
    {
        LOG(eTrace, "Buffer not freed in correct order! buffer %" PRIu64 " | last buffer freed: %" PRIu64 "\n", mem->buffer_count, self->last_free_count);
    }

    self->last_free_count = mem->buffer_count;

    self->allocated_memory_size -= mem->requestedSize;

    //LOG(eTrace, "Freeing memory %ld", mem->requestedSize);
    // g_mutex_clear(&mem->lock);

    ((Allocator*)self->allocator)->free(mem);
    // Free the memory pool slot
    ((MemoryPool*)self->memoryPool)->deallocate(mem);

    g_mutex_unlock(&self->mutex);
}

/**
 * @brief Maps the memory allocated by the RDK Buffer Allocator.
 *
 * This function is called to map the memory allocated by the RDK Buffer Allocator.
 * It returns a pointer to the mapped memory.
 *
 * @param gmem The GstMemory object to map.
 * @param maxsize The maximum size of the mapped memory.
 * @param flags The map flags.
 * @return A pointer to the mapped memory.
 */
static gpointer gst_rdk_mem_map (GstMemory * gmem, gsize maxsize, GstMapFlags flags)
{
    GstRdkMemory *      mem          = (GstRdkMemory *)gmem;
    gpointer            retVal       = NULL;

    RDKPerf perf(__FUNCTION__);

    if (!mem)
    {
        LOG(eError, "No RDK Memory object\n");
        return nullptr;
    }

    if (!mem->svpAllocator)
    {
        LOG(eError, "No SVP allocator\n");
        return nullptr;
    }

    if (!mem->svpAllocator->allocator)
    {
        LOG(eError, "No platform allocator\n");
        return nullptr;
    }

    mem->mmap_count++;

    retVal = (gpointer)((Allocator*)mem->svpAllocator->allocator)->map(mem);

    LOG(eTrace, "Memory mapped count = %ld size = %ld ptr = %p", mem->mmap_count, mem->requestedSize, retVal);

    if(retVal == NULL) {
        LOG(eError, "Failed to map memory");
    }

    return retVal;
}

/**
 * @brief Unmaps the memory allocated by the RDK Buffer Allocator.
 *
 * This function is called to unmap the memory allocated by the RDK Buffer Allocator.
 *
 * @param gmem The GstMemory object to unmap.
 */
static void gst_rdk_mem_unmap (GstMemory * gmem)
{
    GstRdkMemory * mem  = (GstRdkMemory *)gmem;

    RDKPerf perf(__FUNCTION__);

    mem->mmap_count--;

    ((Allocator*)mem->svpAllocator->allocator)->unmap(mem);
}

/**
 * @brief Shares the memory allocated by the RDK Buffer Allocator.
 *
 * This function is called to share the memory allocated by the RDK Buffer Allocator.
 * It returns a GstMemory object representing the shared memory.
 *
 * @param gmem The GstMemory object to share.
 * @param offset The offset of the shared memory.
 * @param size The size of the shared memory.
 * @return A GstMemory object representing the shared memory.
 */
static GstMemory* gst_rdk_mem_share (GstMemory * gmem, gssize offset, gssize size)
{
    RDKPerf perf(__FUNCTION__);
    return NULL;
}

/**
 * @brief Copies the memory allocated by the RDK Buffer Allocator.
 *
 * This function is called to copy the memory allocated by the RDK Buffer Allocator.
 * It returns a GstMemory object representing the copied memory.
 *
 * @param gmem The GstMemory object to copy.
 * @param offset The offset of the copied memory.
 * @param size The size of the copied memory.
 * @return A GstMemory object representing the copied memory.
 */
static GstMemory* gst_rdk_mem_copy (GstMemory * gmem, gssize offset, gssize size)
{
    GST_ERROR("Blocking Memory copy!\n");
    return nullptr;
    // GstRdkMemory *  mem     = (GstRdkMemory *)gmem;
    // GstRdkMemory *  retVal  = NULL;

    // if(size == -1) {
    //     size = mem->requestedSize - offset;
    // }

    // if(offset + size > (gssize)mem->requestedSize) {
    //     //LOG(eError, "Invalid offset and size");
    //     return NULL;
    // }

    // RDKPerf perf(__FUNCTION__);

    // retVal = (GstRdkMemory*)gst_rdk_mem_alloc(gmem->allocator, size, NULL);
    // if(retVal != NULL) {
    //     gpointer dataFrom = gst_rdk_mem_map(gmem, size, GST_MAP_READ);
    //     if(dataFrom != NULL) {
    //         gpointer dataTo = gst_rdk_mem_map(GST_MEMORY_CAST(retVal), size, GST_MAP_WRITE);
    //         if(dataTo != NULL) {
    //             memcpy(dataTo, (uint8_t*)dataFrom + offset, size);
    //             gst_rdk_mem_unmap(gmem);
    //             gst_rdk_mem_unmap(GST_MEMORY_CAST(retVal));

    //         }
    //         else {
    //             LOG(eError, "Failed to map target memory");
    //         }
    //     }
    //     else {
    //         LOG(eError, "Failed to map source memory");
    //     }
    // }
    // else {
    //     LOG(eError, "Out of Memory!!!!");
    // }

    // return (GstMemory*)retVal;
}

/**
 * @brief Checks if two GstRdkMemory objects are contiguous in memory.
 *
 * This function is called to check if two GstRdkMemory objects are contiguous in memory.
 * It returns true if the two memory objects are contiguous, false otherwise.
 *
 * @param mem1 The first GstRdkMemory object.
 * @param mem2 The second GstRdkMemory object.
 * @param offset The offset between the two memory objects.
 * @return True if the memory objects are contiguous, false otherwise.
 */
static gboolean gst_rdk_mem_is_span (GstRdkMemory * mem1, GstRdkMemory * mem2, gsize * offset)
{
    RDKPerf perf(__FUNCTION__);
    return false;
}

/**
 * gst_rdk_svp_allocator_new:
 *
 * Return a new fd allocator.
 *
 * Returns: (transfer full): a new rdk buffer allocator, or NULL if the allocator
 *          isn't available. Use gst_object_unref() to release the allocator after
 *          usage
 *
 */
GstAllocator* gst_rdk_svp_allocator_new (void)
{
    GstAllocator *alloc;

    RDKPerf perf(__FUNCTION__);

    alloc = (GstAllocator*)g_object_new (GST_TYPE_RDK_SVP_ALLOCATOR, NULL);
    gst_object_ref_sink (alloc);

    return alloc;
}

/**
 * gst_is_rdk_secure_memory:
 * @mem: #GstMemory
 *
 * Check if @mem is memory is allocated by the rdk buffer allocator.
 *
 * Returns: %TRUE when @mem has been allocated by the rdk buffer allocator
 *
 */
gboolean gst_is_rdk_secure_memory (GstMemory * gmem)
{
    gboolean        retVal = FALSE;
    GstRdkMemory *  mem    = (GstRdkMemory *)gmem;

    g_return_val_if_fail (mem != NULL, FALSE);

    RDKPerf perf(__FUNCTION__);

    // Is the memory allocated by the rdk svp allocator?
    if(GST_IS_RDK_SVP_ALLOCATOR (gmem->allocator)) {
        // Memory is allocated by the rdk svp allocator
        // Is the memory backed by a secure buffer allocation
        RDK_SVPAllocator *self = GST_RDK_SVP_ALLOCATOR(gmem->allocator);
        retVal = ((Allocator*)self->allocator)->IsSecureAllocation(mem);
    }
    
    return retVal;
}

gboolean gst_get_handle_from_rdk_memory(GstMemory * gmem, int64_t * outHandle)
{
    *outHandle = INVALID_HANDLE;

    g_return_val_if_fail (gst_is_rdk_secure_memory(gmem), FALSE);

    GstRdkMemory *      mem          = (GstRdkMemory *)gmem;

    *outHandle = (int64_t)mem->handle;

    return TRUE;
}

GstMemory* gst_create_rdk_memory(GstAllocator* allocator, GstMemory * inMem)
{
    g_return_val_if_fail(inMem, NULL);
    g_return_val_if_fail(allocator, NULL);
    g_return_val_if_fail(GST_IS_RDK_SVP_ALLOCATOR (allocator), NULL);
    RDK_SVPAllocator *self = GST_RDK_SVP_ALLOCATOR(allocator);

    RDKPerf perf(__FUNCTION__);

    g_mutex_lock(&self->mutex);

    if (gst_is_rdk_secure_memory(inMem))
    {
        LOG(eWarning, "Not creating RDK memory as input memory is already RDK Memory");
        g_mutex_unlock(&self->mutex);
        return inMem;
    }

    GstMemory* retMemory = (GstMemory*) gst_rdk_mem_alloc_no_lock(allocator, inMem->size, NULL);

    if (!retMemory)
    {
        LOG(eError, "Failed to allocate rdk memory");
        g_mutex_unlock(&self->mutex);
        return NULL;
    }

    // Get pointer to the input memory
    GstMapInfo inmapinfo = GST_MAP_INFO_INIT;

    if (gst_memory_map(inMem, &inmapinfo, GST_MAP_READ))
    {
        // Copy the data from the src to the new allocated memory
        RDK_SVPAllocator *self = GST_RDK_SVP_ALLOCATOR(allocator);
        ((Allocator*)self->allocator)->writeData((GstRdkMemory*)retMemory, 0, (void*)inmapinfo.data, 0, inmapinfo.size);

        gst_memory_unmap(inMem, &inmapinfo);
    }
    else
    {
        LOG(eError, "Failed to map input memory for reading");
    }

    g_mutex_unlock(&self->mutex);

#if 0
    GstMapInfo inmapinfo = GST_MAP_INFO_INIT;
    GstMapInfo outmapinfo = GST_MAP_INFO_INIT;

    if (!gst_memory_map(inMem, &inmapinfo, GST_MAP_READ))
    {
        LOG(eError, "Failed to map in memory for reading");
        gst_memory_unref((GstMemory*) retMemory);
        return NULL;
    }

    if (!gst_memory_map(retMemory, &outmapinfo, GST_MAP_WRITE))
    {
        LOG(eError, "Failed to map out memory for writing");
        gst_memory_unmap(inMem, &inmapinfo);
        gst_memory_unref((GstMemory*) retMemory);
        return NULL;
    }

    {
        RDKPerf perf1("copyClearData");
        memcpy((void*)outmapinfo.data, (void*)inmapinfo.data, (size_t) inmapinfo.size);
    }

    gst_memory_unmap(retMemory, &outmapinfo);
    gst_memory_unmap(inMem, &inmapinfo);
#endif
    return retMemory;
}

GstMemory* gst_create_rdk_memory_from_existing_handle(GstAllocator* allocator, const MemHandle handle)
{
    g_return_val_if_fail(allocator, NULL);
    g_return_val_if_fail(GST_IS_RDK_SVP_ALLOCATOR (allocator), NULL);

    RDK_SVPAllocator *self = GST_RDK_SVP_ALLOCATOR(allocator);

    g_return_val_if_fail(self, NULL);

    RDKPerf perf(__FUNCTION__);

    g_mutex_lock(&self->mutex);

    if (self->flushing)
    {
        LOG(eTrace, "First allocation after flush\n");
        self->flushing = false;
    }

    GstRdkMemory* mem = ((MemoryPool*)self->memoryPool)->allocate();
    if(mem == NULL) {
        LOG(eError, "Failed to allocate memory block in memory pool");
        g_mutex_unlock(&self->mutex);
        return NULL;
    }

    MI_SVP_SecureHandle_t* pSecureHandle = (MI_SVP_SecureHandle_t*) handle;

    gst_memory_init(GST_MEMORY_CAST (mem),
        (GstMemoryFlags)0,
        allocator,
        NULL,   //parent
        pSecureHandle->u64SecMemLength,
        0,  // alignment
        0,  // offset
        pSecureHandle->u64SecMemLength);

    mem->svpAllocator = self;
    mem->is_consumed = false;
    mem->requestedSize = pSecureHandle->u64SecMemLength;
    mem->is_actual_allocation = true;

    if (!((Allocator*)self->allocator)->wrap(mem, handle))
    {
        LOG(eError, "Failed to wrap handle in memory object\n");
        ((MemoryPool*)self->memoryPool)->deallocate(mem);
        g_mutex_unlock(&self->mutex);
        return NULL;
    }

    mem->buffer_count = ++self->allocation_count;
    self->allocated_memory_size += mem->requestedSize;

    log_allocator_statistics_if_required(self, false);

    g_mutex_unlock(&self->mutex);

    return (GstMemory*) mem;
}

gboolean gst_check_free_memory_no_lock(GstAllocator* allocator, size_t * freeSize)
{
    g_return_val_if_fail(allocator, FALSE);
    g_return_val_if_fail(GST_IS_RDK_SVP_ALLOCATOR (allocator), FALSE);
    g_return_val_if_fail(freeSize, FALSE);

    RDK_SVPAllocator *self = GST_RDK_SVP_ALLOCATOR(allocator);

    g_return_val_if_fail(self, FALSE);

    RDKPerf perf(__FUNCTION__);

    if (!((Allocator*)self->allocator)->get_available_memory(freeSize))
    {
        LOG(eError, "Failed to query available memory in svp allocator");
        return false;
    }

    return true;
}

gboolean gst_check_free_memory(GstAllocator* allocator, size_t * freeSize)
{
    g_return_val_if_fail(allocator, FALSE);
    g_return_val_if_fail(GST_IS_RDK_SVP_ALLOCATOR (allocator), FALSE);
    RDK_SVPAllocator *self = GST_RDK_SVP_ALLOCATOR(allocator);

    g_mutex_lock(&self->mutex);

    gboolean ret = gst_check_free_memory_no_lock(allocator, freeSize);

    g_mutex_unlock(&self->mutex);
    return ret;
}

void gst_notify_flush(GstAllocator* allocator)
{
    g_return_if_fail(allocator);
    g_return_if_fail(GST_IS_RDK_SVP_ALLOCATOR (allocator));

    RDK_SVPAllocator *self = GST_RDK_SVP_ALLOCATOR(allocator);

    g_mutex_lock(&self->mutex);

    self->last_allocation_before_flush = self->allocation_count;

    /*
        Any pending unconsumed frees are most likely due to
        the flush moving through the pipeline and therefore not leaks.
    */
    self->pending_unconsumed_free_count = 0;

    log_allocator_statistics_if_required(self, true);

    self->flushing = true;

    ((Allocator*)self->allocator)->flush();

    g_mutex_unlock(&self->mutex);
}

void gst_consume_rdk_memory(GstMemory * gmem)
{
    g_return_if_fail(gmem);
    g_return_if_fail (gst_is_rdk_secure_memory(gmem));

    GstRdkMemory * mem = (GstRdkMemory *)gmem;

    mem->is_consumed = true;
}

void gst_revoke_allocator(GstAllocator* allocator)
{
    g_return_if_fail(allocator);
    g_return_if_fail(GST_IS_RDK_SVP_ALLOCATOR (allocator));

    RDK_SVPAllocator *self = GST_RDK_SVP_ALLOCATOR(allocator);

    g_mutex_lock(&self->mutex);

    ((Allocator*)self->allocator)->revoke();

    g_mutex_unlock(&self->mutex);
}
