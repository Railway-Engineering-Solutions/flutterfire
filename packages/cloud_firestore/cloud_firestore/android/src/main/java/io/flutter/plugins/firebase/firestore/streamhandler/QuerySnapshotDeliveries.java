/*
 * Copyright 2026, the Chromium project authors.  Please see the AUTHORS file
 * for details. All rights reserved. Use of this source code is governed by a
 * BSD-style license that can be found in the LICENSE file.
 */

package io.flutter.plugins.firebase.firestore.streamhandler;

import java.util.ArrayList;
import java.util.HashSet;
import java.util.Iterator;
import java.util.List;
import java.util.Set;

/**
 * Tracks the query snapshots of one Firestore instance that Dart has not fully received yet.
 *
 * <p>A chunked snapshot takes several turns of the delivery executor, so running a snapshotsInSync
 * event on that executor is not enough to keep it behind the snapshots it follows. It waits here
 * for the snapshots that were in flight when it arrived, and only for those.
 */
public final class QuerySnapshotDeliveries {
  private final Set<Object> inFlight = new HashSet<>();
  private final List<Waiter> waiters = new ArrayList<>();

  /** Registers a snapshot and returns the token to pass to {@link #finish}. */
  synchronized Object begin() {
    Object token = new Object();
    inFlight.add(token);
    return token;
  }

  /** Marks a snapshot as delivered or dropped. Finishing a token twice does nothing. */
  void finish(Object token) {
    List<Runnable> ready = new ArrayList<>();
    synchronized (this) {
      if (!inFlight.remove(token)) {
        return;
      }
      Iterator<Waiter> iterator = waiters.iterator();
      while (iterator.hasNext()) {
        Waiter waiter = iterator.next();
        waiter.remaining.remove(token);
        if (waiter.remaining.isEmpty()) {
          iterator.remove();
          ready.add(waiter.action);
        }
      }
    }
    for (Runnable action : ready) {
      action.run();
    }
  }

  /** Runs {@code action} once every snapshot now in flight has finished. */
  void afterInFlight(Runnable action) {
    synchronized (this) {
      if (!inFlight.isEmpty()) {
        waiters.add(new Waiter(new HashSet<>(inFlight), action));
        return;
      }
    }
    action.run();
  }

  private static final class Waiter {
    final Set<Object> remaining;
    final Runnable action;

    Waiter(Set<Object> remaining, Runnable action) {
      this.remaining = remaining;
      this.action = action;
    }
  }
}
