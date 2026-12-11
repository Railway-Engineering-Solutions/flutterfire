// Copyright 2026, the Chromium project authors.  Please see the AUTHORS file
// for details. All rights reserved. Use of this source code is governed by a
// BSD-style license that can be found in the LICENSE file.

#include "../query_snapshot_transport.h"

#include <gtest/gtest.h>

namespace cloud_firestore_windows {
namespace {
using flutter::CustomEncodableValue;
using flutter::EncodableList;
using flutter::EncodableMap;
using flutter::EncodableValue;

const InternalSnapshotMetadata metadata(false, false);

struct Document {
  int index;
  const Document& reference() const { return *this; }
  std::string path() const { return "features/" + std::to_string(index); }
  InternalSnapshotMetadata metadata() const {
    return InternalSnapshotMetadata(false, false);
  }
};

InternalDocumentChange Change(const Document& document) {
  EncodableMap data;
  data[EncodableValue("value")] = EncodableValue(std::string(1024, 'x'));
  return InternalDocumentChange(
      DocumentChangeType::kAdded,
      InternalDocumentSnapshot(document.path(), &data, metadata), -1,
      document.index);
}

TEST(QuerySnapshotTransport, SharedValuesKeepTheOriginalGetEncoding) {
  const auto& codec = FirebaseFirestoreHostApi::GetCodec();
  const auto change = Change({0});
  EncodableValue doc = CustomEncodableValue(change.document());
  EncodableValue item = CustomEncodableValue(change);
  const auto encode = [&](const EncodableValue& d, const EncodableValue& c) {
    return codec.EncodeMessage(CustomEncodableValue(
        InternalQuerySnapshot(EncodableList{d}, EncodableList{c}, metadata)));
  };
  EXPECT_EQ(*encode(doc, item),
            *encode(ShareQueryValue(doc), ShareQueryValue(item)));
}

TEST(QuerySnapshotTransport, OneChangeReadsOnlyOneDocumentBody) {
  const auto& codec = flutter::StandardMethodCodec::GetInstance(
      &FirebaseFirestoreHostApiCodecSerializer::GetInstance());
  std::vector<Document> documents;
  for (int i = 0; i < 9647; ++i) documents.push_back({i});
  size_t reads = 0;
  auto parse = [&](const Document& document) {
    ++reads;
    return Change(document);
  };
  const auto initial =
      EncodeQueryDelta(codec, 1, metadata, documents, documents, parse);
  EXPECT_EQ(reads, documents.size());
  EXPECT_EQ(initial.events.size(), 2 + (documents.size() + 31) / 32);
  reads = 0;
  const auto delta = EncodeQueryDelta(codec, 2, metadata, documents,
                                      std::vector<Document>{{42}}, parse);
  EXPECT_EQ(reads, 1u);
  EXPECT_EQ(delta.events.size(), 3u);
  EXPECT_LT(delta.bytes, initial.bytes / 10);
}
}  // namespace
}  // namespace cloud_firestore_windows
