#pragma once

#include "Domain/TransitTables.h"
#include <SmartTransit/Types/Response.h>

namespace smarttransit {

// 在完整的内存副本上组装一条线路。预览和正式保存共用这套逻辑。
class LineService {
public:
    explicit LineService(const TransitTables& tables) : data_(tables) {}

    LineDraft edit(LineId id) const;
    LineInfo describe(LineId id) const;
    Response<LineId> prepare(const LineDraft& input, TransitTables& draft) const;
    static void erase(TransitTables& draft, LineId id);

private:
    const TransitTables& data_;
};

} // namespace smarttransit
