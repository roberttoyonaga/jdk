/*
 * Copyright (c) 2026, Oracle and/or its affiliates. All rights reserved.
 * DO NOT ALTER OR REMOVE COPYRIGHT NOTICES OR THIS FILE HEADER.
 *
 * This code is free software; you can redistribute it and/or modify it
 * under the terms of the GNU General Public License version 2 only, as
 * published by the Free Software Foundation.
 *
 * This code is distributed in the hope that it will be useful, but WITHOUT
 * ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or
 * FITNESS FOR A PARTICULAR PURPOSE.  See the GNU General Public License
 * version 2 for more details (a copy is included in the LICENSE file that
 * accompanied this code).
 *
 * You should have received a copy of the GNU General Public License version
 * 2 along with this work; if not, write to the Free Software Foundation,
 * Inc., 51 Franklin St, Fifth Floor, Boston, MA 02110-1301 USA.
 *
 * Please contact Oracle, 500 Oracle Parkway, Redwood Shores, CA 94065 USA
 * or visit www.oracle.com if you need additional information or have any
 * questions.
 *
 */

#include "nmt/nmtVMACache.hpp"
#include "memory/resourceArea.hpp"
#include "utilities/bitMap.inline.hpp"
#include "unittest.hpp"

// Check that the NMT cache properly handles NMT regions that span multiple VMAs.
TEST_VM(NMTVMACacheTest, test_lookup_split_region) {
  CachedNMTInformation cache;
  // Add a couple NMT regions to the cache. The mtThreadStack NMT region spans 2 VMAs.
  cache.add((const void*)0x1000, (const void*)0x101000, mtThreadStack);
  cache.add((const void*)0x200000, (const void*)0x300000, mtGC);

  ResourceMark rm;

  // Simulate inspection of guard page VMA
  {
    ResourceBitMap bm(mt_number_of_tags);
    cache.lookup((const void*)0x1000, (const void*)0x2000, bm);
    EXPECT_TRUE(bm.at((BitMap::idx_t)mtThreadStack));
  }
  // Simulate inspection of thread stack VMA
  {
    ResourceBitMap bm(mt_number_of_tags);
    cache.lookup((const void*)0x2000, (const void*)0x101000, bm);
    EXPECT_TRUE(bm.at((BitMap::idx_t)mtThreadStack)) << "VMA should still be tagged mtThreadStack";
  }
  // Simulate inspection of VMA used by GC corresponding to the next NMT region in the cache.
  {
    ResourceBitMap bm(mt_number_of_tags);
    cache.lookup((const void*)0x200000, (const void*)0x300000, bm);
    EXPECT_TRUE(bm.at((BitMap::idx_t)mtGC));
  }
}

// Check the case where multiple NMT regions overlap the same VMA
TEST_VM(NMTVMACacheTest, test_one_vma_many_nmt) {
  CachedNMTInformation cache;
  cache.add((const void*)0x1000, (const void*)0x2000, mtTracing);
  cache.add((const void*)0x2000, (const void*)0x4000, mtTest);
  cache.add((const void*)0x4000, (const void*)0x7000, mtGC);

  CachedNMTInformation::IntersectionResult result = cache.find_intersections((const void*)0x1000, (const void*)0x7000);
  EXPECT_TRUE(result.count == 3);
  EXPECT_TRUE(pointer_delta(result.intersections[0].to, result.intersections[0].from, 1) == 0x1000);
  EXPECT_TRUE(result.intersections[0].tag == mtTracing);
  EXPECT_TRUE(pointer_delta(result.intersections[1].to, result.intersections[1].from, 1) == 0x2000);
  EXPECT_TRUE(result.intersections[1].tag == mtTest);
  EXPECT_TRUE(pointer_delta(result.intersections[2].to, result.intersections[2].from, 1) == 0x3000);
  EXPECT_TRUE(result.intersections[2].tag == mtGC);
}

// Check the case where the NMT region extends beyond the VMA
TEST_VM(NMTVMACacheTest, test_ensure_clamped) {
  CachedNMTInformation cache;
  cache.add((const void*)0x1000, (const void*)0x5000, mtTest);

  CachedNMTInformation::IntersectionResult result = cache.find_intersections((const void*)0x2000, (const void*)0x3000);
  EXPECT_TRUE(result.count == 1);
  EXPECT_TRUE(result.intersections[0].tag == mtTest);
  EXPECT_TRUE(pointer_delta(result.intersections[0].to, result.intersections[0].from, 1) == 0x1000);
}

// Check the case where multiple VMAs overlap the same NMT region
TEST_VM(NMTVMACacheTest, test_one_nmt_many_vma) {
  CachedNMTInformation cache;
  cache.add((const void*)0x1000, (const void*)0x5000, mtTest);

  CachedNMTInformation::IntersectionResult result = cache.find_intersections((const void*)0x1000, (const void*)0x3000);
  EXPECT_TRUE(result.count == 1);
  EXPECT_TRUE(result.intersections[0].tag == mtTest);
  EXPECT_TRUE(pointer_delta(result.intersections[0].to, result.intersections[0].from, 1) == 0x2000);

  result = cache.find_intersections((const void*)0x3000, (const void*)0x5000);
  EXPECT_TRUE(result.count == 1);
  EXPECT_TRUE(result.intersections[0].tag == mtTest);
  EXPECT_TRUE(pointer_delta(result.intersections[0].to, result.intersections[0].from, 1) == 0x2000);
}

//Check the case where the VMA has no associated NMT region
TEST_VM(NMTVMACacheTest, test_one_vma_no_nmt) {
  CachedNMTInformation cache;

  CachedNMTInformation::IntersectionResult result = cache.find_intersections((const void*)0x1000, (const void*)0x2000);
  EXPECT_TRUE(result.count == 0);
}

