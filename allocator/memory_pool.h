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

// Include for size_t
#include <stddef.h>
#include <stdio.h>

#include <vector>

#include "rdk_svp_allocator.h"

class MemoryPool {
public:
    MemoryPool(size_t initialDepth);
    ~MemoryPool();

    GstRdkMemory* allocate();
    void deallocate(GstRdkMemory* slot);

private:
    struct Block
    {
        Block*          prev;
        GstRdkMemory    element[1]; // Flexible array member
    };

    size_t                      blockSize;
    size_t                      allocatedSlots;
    Block*                      currentBlock;
    std::vector<GstRdkMemory*>  freeSlots;

    void addBlock();
};
