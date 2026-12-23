/*
 * Copyright 2026, the Chromium project authors.  Please see the AUTHORS file
 * for details. All rights reserved. Use of this source code is governed by a
 * BSD-style license that can be found in the LICENSE file.
 */

package io.flutter.plugins.firebase.firestore.streamhandler;

import static org.junit.Assert.assertEquals;

import java.util.ArrayList;
import java.util.Arrays;
import java.util.Collections;
import java.util.List;
import org.junit.Test;

public class QuerySnapshotDeliveriesTest {
  private final QuerySnapshotDeliveries deliveries = new QuerySnapshotDeliveries();
  private final List<String> events = new ArrayList<>();

  @Test
  public void runsImmediatelyWhenNothingIsInFlight() {
    deliveries.afterInFlight(() -> events.add("sync"));

    assertEquals(Collections.singletonList("sync"), events);
  }

  @Test
  public void waitsForEverySnapshotInFlight() {
    Object first = deliveries.begin();
    Object second = deliveries.begin();
    deliveries.afterInFlight(() -> events.add("sync"));

    deliveries.finish(second);
    assertEquals(Collections.emptyList(), events);

    deliveries.finish(first);
    assertEquals(Collections.singletonList("sync"), events);
  }

  @Test
  public void doesNotWaitForLaterSnapshots() {
    Object first = deliveries.begin();
    deliveries.afterInFlight(() -> events.add("first sync"));
    Object second = deliveries.begin();
    deliveries.afterInFlight(() -> events.add("second sync"));

    deliveries.finish(first);
    assertEquals(Collections.singletonList("first sync"), events);

    deliveries.finish(first);
    deliveries.finish(second);
    assertEquals(Arrays.asList("first sync", "second sync"), events);
  }
}
