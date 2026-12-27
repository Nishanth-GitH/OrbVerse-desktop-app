// Copyright 2026 The Orbverse Project. All rights reserved.
// Use of this source code is governed by a BSD-style license that can be
// found in the LICENSE file.

#include "components/orbverse_adblock/core/adblock_types.h"

namespace orbverse_adblock {

RequestInfo::RequestInfo() = default;
RequestInfo::RequestInfo(const RequestInfo&) = default;
RequestInfo& RequestInfo::operator=(const RequestInfo&) = default;
RequestInfo::~RequestInfo() = default;

CheckResult::CheckResult() = default;
CheckResult::CheckResult(const CheckResult&) = default;
CheckResult& CheckResult::operator=(const CheckResult&) = default;
CheckResult::CheckResult(CheckResult&&) = default;
CheckResult& CheckResult::operator=(CheckResult&&) = default;
CheckResult::~CheckResult() = default;

CosmeticPayload::CosmeticPayload() = default;
CosmeticPayload::CosmeticPayload(const CosmeticPayload&) = default;
CosmeticPayload& CosmeticPayload::operator=(const CosmeticPayload&) = default;
CosmeticPayload::CosmeticPayload(CosmeticPayload&&) = default;
CosmeticPayload& CosmeticPayload::operator=(CosmeticPayload&&) = default;
CosmeticPayload::~CosmeticPayload() = default;

}  // namespace orbverse_adblock
