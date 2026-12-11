// Copyright 2026, the Chromium project authors.  Please see the AUTHORS file
// for details. All rights reserved. Use of this source code is governed by a
// BSD-style license that can be found in the LICENSE file.

#ifndef FLUTTER_PLUGIN_CLOUD_FIRESTORE_QUERY_SNAPSHOT_OBSERVER_H_
#define FLUTTER_PLUGIN_CLOUD_FIRESTORE_QUERY_SNAPSHOT_OBSERVER_H_

#include <cstddef>
#include <string_view>

namespace cloud_firestore_windows {

// Optional observer for the statically linked Windows host. Install once
// before starting Firestore. Map collection names to constant labels at
// registration so no path, query arguments or document data enter a trace.
struct QuerySnapshotObserver {
  const char* (*label)(std::string_view collection) noexcept = nullptr;
  void (*record)(const char* label, bool listener, size_t documents,
                 size_t changes, size_t encoded_bytes) noexcept = nullptr;
};

inline QuerySnapshotObserver query_snapshot_observer;

inline const char* QueryLabel(std::string_view path) {
  const auto label = query_snapshot_observer.label;
  return label ? label(path.substr(path.rfind('/') + 1)) : nullptr;
}

inline void RecordQuery(const char* label, bool listener, size_t documents,
                        size_t changes, size_t encoded_bytes = 0) {
  if (const auto record = query_snapshot_observer.record) {
    record(label, listener, documents, changes, encoded_bytes);
  }
}

}  // namespace cloud_firestore_windows

#endif  // FLUTTER_PLUGIN_CLOUD_FIRESTORE_QUERY_SNAPSHOT_OBSERVER_H_
