// Copyright 2026, the Chromium project authors.  Please see the AUTHORS file
// for details. All rights reserved. Use of this source code is governed by a
// BSD-style license that can be found in the LICENSE file.

#ifndef FLUTTER_PLUGIN_CLOUD_FIRESTORE_QUERY_SNAPSHOT_TRANSPORT_H_
#define FLUTTER_PLUGIN_CLOUD_FIRESTORE_QUERY_SNAPSHOT_TRANSPORT_H_

#include <flutter/standard_method_codec.h>

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "messages.g.h"

namespace cloud_firestore_windows {

// Pigeon and Flutter copy the enclosing lists several times. Keep the nested
// field maps shared until the serializer visits their individual entries.
using SharedQueryValue = std::shared_ptr<const flutter::EncodableValue>;

inline flutter::EncodableValue ShareQueryValue(flutter::EncodableValue value) {
  return flutter::CustomEncodableValue(
      std::make_shared<const flutter::EncodableValue>(std::move(value)));
}

// Encoded off the platform thread. Queue only the finished bytes, never the
// complete collection of nested EncodableMaps. Reuse the Android chunk framing
// with an ordered path/metadata index in place of the separate documents.
struct QuerySnapshotEnvelopes {
  std::vector<std::unique_ptr<std::vector<uint8_t>>> events;
  size_t bytes = 0;
};

template <typename Documents, typename Changes, typename ParseChange>
QuerySnapshotEnvelopes EncodeQueryDelta(
    const flutter::StandardMethodCodec& codec, int64_t id,
    const InternalSnapshotMetadata& metadata, const Documents& documents,
    const Changes& changes, ParseChange parse_change) {
  using flutter::CustomEncodableValue;
  using flutter::EncodableList;
  using flutter::EncodableMap;
  using flutter::EncodableValue;
  QuerySnapshotEnvelopes result;
  const auto event = [id](int32_t kind) {
    return EncodableMap{
        {EncodableValue("firestoreQuerySnapshotChunk"), EncodableValue(true)},
        {EncodableValue("snapshotId"), EncodableValue(id)},
        {EncodableValue("kind"), EncodableValue(kind)}};
  };
  const auto encode = [&](const EncodableValue& message) {
    auto wire = codec.EncodeSuccessEnvelope(&message);
    result.bytes += wire->size();
    result.events.push_back(std::move(wire));
  };

  {
    EncodableMap start = event(0);
    start.emplace(EncodableValue("documentCount"),
                  EncodableValue(static_cast<int64_t>(documents.size())));
    start.emplace(EncodableValue("documentChangeCount"),
                  EncodableValue(static_cast<int64_t>(changes.size())));
    start.emplace(EncodableValue("payload"), CustomEncodableValue(metadata));
    auto& paths =
        start[EncodableValue("documentPaths")].emplace<EncodableList>();
    auto& flags =
        start[EncodableValue("documentFlags")].emplace<std::vector<uint8_t>>();
    paths.reserve(documents.size());
    flags.reserve(documents.size());
    for (const auto& document : documents) {
      paths.emplace_back(document.reference().path());
      const auto meta = document.metadata();
      flags.push_back(static_cast<uint8_t>((meta.has_pending_writes() ? 1 : 0) |
                                           (meta.is_from_cache() ? 2 : 0)));
    }
    EncodableValue message;
    message.emplace<EncodableMap>(std::move(start));
    encode(message);
  }

  // Each changed document carries its data once, including the initial series
  // of adds. Discard each parsed batch before constructing the next.
  constexpr size_t kBatch = 32;
  for (size_t i = 0; i < changes.size();) {
    EncodableValue message;
    EncodableMap& chunk = message.emplace<EncodableMap>(event(2));
    auto& batch = chunk[EncodableValue("payload")].emplace<EncodableList>();
    batch.reserve(kBatch);
    while (i < changes.size() && batch.size() < kBatch) {
      batch.emplace_back(CustomEncodableValue(parse_change(changes[i++])));
    }
    encode(message);
  }
  encode(EncodableValue(event(3)));
  return result;
}

}  // namespace cloud_firestore_windows

#endif  // FLUTTER_PLUGIN_CLOUD_FIRESTORE_QUERY_SNAPSHOT_TRANSPORT_H_
