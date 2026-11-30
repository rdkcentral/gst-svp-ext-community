/**
 * @file memory_pool.cpp
 * @brief Implementation of the memory pool for GstMemory objects.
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

// Create a memory pool for the GstRdkMemory objects

#include "memory_pool.h"
#include "gst_svp_logging.h"

MemoryPool::MemoryPool(size_t initialDepth)
: blockSize(initialDepth)
, allocatedSlots(0)
, currentBlock(nullptr)
, freeSlots()
{
    addBlock();
}

MemoryPool::~MemoryPool()
{
    // Make sure that there are not outstanding memory slots
    if (allocatedSlots != freeSlots.size()) {
        LOG(eError, "MemoryPool: Memory leak detected. %zu slots are still allocated.\n", allocatedSlots - freeSlots.size());
    }

    while (currentBlock) {
        Block* prev = currentBlock->prev;
        delete[] reinterpret_cast<uint8_t*>(currentBlock);
        currentBlock = prev;
    }
}

GstRdkMemory* MemoryPool::allocate()
{
    if (freeSlots.empty()) {
        addBlock();
    }
    GstRdkMemory* slot = freeSlots.back();
    freeSlots.pop_back();
    return slot;
}

void MemoryPool::deallocate(GstRdkMemory* slot)
{
    if (!slot)
    {
        LOG(eError, "Cannot deallocate null ptr\n");
        return;
    }

    bool slot_is_valid_ptr = false;

    Block* block = currentBlock;
    while (block) {
        Block* prev = block->prev;

        void * first_mem_object = (void*) block->element;
        void * last_mem_object =  (void*) &block->element[blockSize - 1];

        if (slot >= first_mem_object && slot <= last_mem_object)
        {
            ptrdiff_t size_between_slot_and_end = (uint8_t*) last_mem_object - (uint8_t*) slot;

            if ((size_t) size_between_slot_and_end % sizeof(GstRdkMemory) != 0)
            {
                LOG(eError, "Slot %p, is not aligned in GstRdkMemory pool! (start %p, end %p) - mis-aligned by %zu bytes\n",
                    slot, first_mem_object, last_mem_object, ((size_t) size_between_slot_and_end % sizeof(GstRdkMemory)));
            }
            else
            {
                slot_is_valid_ptr = true;
                break;
            }
        }

        block = prev;
    }

    if (!slot_is_valid_ptr)
    {
        LOG(eError, "Pushing invalid slot %p into memory pool\n", slot);
    }

    uint8_t* ptr = reinterpret_cast<uint8_t*>(slot);
    // clear the slot
    memset(ptr, 0, sizeof(GstRdkMemory));

    freeSlots.push_back(slot);
}

void MemoryPool::addBlock()
{
    // Calculate the size of the block (first element is allocated with Block structure)
    size_t blockSizeInBytes = sizeof(Block) + (blockSize - 1) * sizeof(GstRdkMemory);
    // Allocate memory for the block
    uint8_t* ptr = new uint8_t[blockSizeInBytes];

    // Initialize the block to 0
    memset(ptr, 0, blockSizeInBytes);
    // Cast the memory to a Block
    Block* newBlock = reinterpret_cast<Block*>(ptr);
    // Keep track of the allocated blocks
    newBlock->prev = currentBlock;
    currentBlock = newBlock;

    allocatedSlots += blockSize;

    for (size_t i = 0; i < blockSize; ++i) {
        freeSlots.push_back(&newBlock->element[i]);
    }
}
