# 智能公交管理系统 · 内存表设计

[TransitTables](../Core/src/Domain/TransitTables.h) 的一个实例代表一份公交数据。`TransitTables db;` 创建 13 张空表。每张表用 `HashTable<主键类型, 行类型>` 存储，键就是主键，行里只放其他字段。公共接口在副本中分配非零编号，正式提交时一并保存编号进度。

## 表与字段

### 站点和通道

定义见 [Station.h](../Core/src/Domain/Station/Station.h)。

| 表 | 主键 | 行字段 | 关联与约束 |
| --- | --- | --- | --- |
| `stations` | `StationId` | `name, underMaintenance` | 逻辑站点。允许同名，按编号区分 |
| `stationNodes` | `StationNodeId` | `stationId, kind, name, underMaintenance` | 客运节点属于一个站点。撤站后仍连接道路的节点转为无所属站点的 RoadPoint |
| `walkingEdges` | `WalkingEdgeId` | `from, to, name, distanceMeters, walkSeconds` | 两端引用站内节点。不同通道可以连接同一对节点，每个方向单独记录 |

例如“人民广场”是一个站点，北站台、南站台和 A 口属于它。站内通行时间由通道记录给出。同属一个站点不会自动创建零耗时通道。

### 物理道路

[RoadSegment](../Core/include/SmartTransit/DTO/Network.h) 是一段定向的道路。表 `roadSegments` 以 `RoadSegmentId` 为键，存储 `from, to, distanceMeters, baseTravelSeconds, name`。距离和基准行驶时间均为正。平行道路用独立编号区分，反向行驶要另建反向道路。

### 线路和站序

定义见 [BusLine.h](../Core/src/Domain/Line/BusLine.h)。

| 表 | 主键 | 行字段 | 关联与约束 |
| --- | --- | --- | --- |
| `lines` | `LineId` | `number, fareCents` | 路号为唯一字符串，可表示“夜1”。票价以分计 |
| `patterns` | `RoutePatternId` | `lineId, direction` | 一条线路可以有独立的上行、下行、单向环线、内环或外环 |
| `lineStops` | `LineStopId` | `patternId, nodeId, sequence` | 每条路径至少两次停靠，站序从 1 开始连续且唯一，只能停靠站台 |
| `routeEdges` | 出发 `LineStopId` | `to, roads` | 指向下一次停靠，`roads` 按顺序引用一个或多个物理路段。环线末站连回首站 |

每个行驶区间对应一组有序的路段编号，多个区间可以引用同一个路段。在内存里用 `std::vector<RoadSegmentId>` 存储，未来持久化时可按出发停靠编号和顺序号拆成关系表。每条路的终点必须等于下一条路的起点，首尾必须与区间两端的站台吻合。距离和时间按需汇总到 64 位整数，区间内没有重复保存权重。

每个运行方向有独立的站序。对路径 A → B → C → B → D，两个 B 可以引用同一站台，但分别拥有自己的停靠编号。由于每条路径上的每次停靠只有一个直接后继，用出发停靠编号作为区间主键即可。分支或区间车可以另建运行路径。

**线路查站点**沿 `lines → patterns → lineStops → stationNodes → stations` 查找。停靠记录按 `sequence` 排序，普通路径取首末两次停靠即可得到起终点。环线的最后一条区间表示回到起始站。

**站点查线路**沿相反方向查找，按 `LineId` 去重。同一站点的多个站台、多个方向或重复停靠都可能命中同一路号。哈希表的 `keys()` 返回当前全部键，遍历顺序与站序无关。

### 运营、车辆与班次

表内记录见 [Operations.h](../Core/src/Domain/Operation/Operations.h)，班次、运行记录和公开查询结果见 [Operation.h](../Core/include/SmartTransit/DTO/Operation.h)。

| 表 | 主键 | 行字段 | 关联与约束 |
| --- | --- | --- | --- |
| `servicePlans` | `ServicePlanId` | `patternId, weekday` | 同一路径同一星期几至多一份计划 |
| `servicePeriods` | `ServicePeriodId` | `planId, startSeconds, endSeconds, headwaySeconds` | 一个计划可有多个时段，时段左闭右开，允许首尾相接，间隔为正 |
| `vehicles` | `VehicleId` | `fleetNumber, capacity` | 车辆自编号唯一，载客量为正 |
| `trips` | `TripId` | `periodId, vehicleId, serviceDay, departureSeconds` | 引用时段和车辆，计划发车时间必须落在对应时段的发车点上 |
| `runRecords` | `RunRecordId` | `tripId, delaySeconds, boardings, cancelled` | 每个班次至多一份汇总。取消班次的上车人次为 0 |

初版模拟按第 1 天为周一计算。所有发车时间从**运营日零点**起算，时段以起始时刻为首个发车点。周一 22:00 至次日 01:00 每半小时发车，结束值为 90,000 秒。周二 00:30 的班次仍属周一运营日，发车值为 88,200 秒。01:00 恰好在右端点，不属于该时段。

### 运营索引

提交副本时，根据上述表重建 [OperationIndex](../Core/src/Domain/Operation/OperationIndex.h)。同一路径在同一个计划发车时刻只允许一趟车，跨运营日也要检查。每辆车按实际出发时刻排序，前一趟的到达时间可以等于后一趟的发车时间。调整延误、撤销取消记录、修改道路用时都可能导致占用重叠，冲突时不提交副本。

[TripTimeline](../Core/src/Domain/Operation/TripTimeline.cpp) 按行驶顺序把物理路段展开成顺序表，累计秒数与米数，并从后往前记录下一开放停靠点。各班次共享相同路径的顺序表。设全线有 n 个物理点，正向累计与反向标记各遍历一遍，时间和空间开销均为 O(n)。按班次和路径编号查到表后，二分定位需要 O(log n)，前端计算该段上的坐标需要 O(1)。[全线图定位](PublicAPI.md#全线图定位) 解释了途经点下标和计划停靠下标的区别。

## 一次内存操作

[示例源码](../examples/TransitTablesDemo.cpp) 创建一条夜班线路、两个站点、一份跨日计划和一次班次记录。它按停靠编号反查站名，再尝试在副本里改名并删除仍在使用的站台。

在项目根目录用已配置 MinGW 的终端执行下列命令。这里沿用 CLion 的 MinGW 构建目录，示例需链接核心库并访问内部表。

```powershell
cmake --build cmake-build-debug --target SmartTransit.Core
g++ -std=c++17 -static -ICore/include -ICore/src examples/TransitTablesDemo.cpp cmake-build-debug/Core/libSmartTransit.Core.a -lodbc32 -o cmake-build-debug/bin/TransitTablesDemo.exe
.\cmake-build-debug\bin\TransitTablesDemo.exe
```

预期输出

```text
人民广场
道路 #1 必须连接两个不同的站台或道路途经点
人民广场
```

## 修改与校验

1. 复制当前数据，例如 `auto draft = db;`。
2. 在副本上调用表的 `insert`、`find`、`update`、`erase`。重复主键会被 `insert` 当场拒绝，修改和删除不存在的键会返回 `false`。
3. 完成一批修改后调用 [draft.validate()](../Core/src/Domain/TransitTables.cpp)。通过时返回空字符串，失败时返回一条带表名和编号的原因。可在同一批中先补齐外键或重排站序。
4. 有错误就丢弃副本，原数据保持不变。原表的直接操作用于初始化或组装副本，不会自动回滚，也不会推进版本。运行中的写操作通过 `TransitTables::commit` 统一校验和交换副本。新数据从 [公共接口](PublicAPI.md) 写入时由核心库分配编号。

`createSmartTransit()` 创建空白访客会话。`openSmartTransit()` 按启动选项读取完整存档，首次打开可加载示例。[道路图](../Core/src/Domain/Line/RoadNetwork.cpp) 按需从已提交的物理路段构建，图内下标不作为业务主键。

## 站点维护和撤站

[StationService](../Core/src/Domain/Station/StationService.h) 是内部实现，绑定一份内存表。新增和改名使用 `addStation`、`renameStation`，主键由调用方提供。按编号用 `findStation` 取副本，按站名片段用 `searchStations` 查询。空关键字列出全部站点，结果按编号升序排列。

### 临时维护

```cpp
StationService stations(db);
stations.setPlatformMaintenance(StationNodeId{21}, true);   // 北站台维修
stations.setStationMaintenance(StationId{2}, true);          // 整站暂停
stations.setStationMaintenance(StationId{2}, false);         // 北站台仍在维修
stations.setPlatformMaintenance(StationNodeId{21}, false);  // 完工，恢复原停靠
```

- `isStopOpen` 同时检查站点和站台。维修站台暂停上下客，已在车上的乘客可以随车通过。车辆始终按原有 `routeEdges` 行驶，行驶时间不包含上下客耗时。
- `isWalkOpen` 要求通道两端都开放。不能借助维修中的站台换乘，也不会自动改到对向站台。
- `linesAt(id)` 查计划经过的线路。`linesAt(id, true)` 只保留在该站仍有开放停靠的线路，按线路编号去重。这里只判断站台是否开放，未按时刻表筛班次。
- 结束维护时显式设置为 `false`，无需重建路径。临时关闭首末站也不改发车点和班次时刻。没有设置定时解封或道路绕行。

### 永久调整

[停靠调整](../Core/src/Domain/Station/StopRemoval.cpp) 使用 `previewCancelStop(LineStopId)` 取消某一次停靠，用 `previewRemoveStation(StationId)` 撤销整站，后者同时移除所有方向中对应的停靠和相连步行通道。仍被道路引用的站台改作道路途经点，其他节点删除。最后一条相关道路删除时同步清理途经点。两种操作都先在副本上执行。

- 从 `preview()->paths` 可以查看受影响路径调整前后的停靠编号。中间停靠被取消时按顺序拼接原区间的路段编号。普通路径首末站自动向内顺延，环线保留闭合区间。任一路径少于两次停靠，整批修改失败。
- 普通路径也可以截短。假设 1 号路径的停靠编号依次为 101、102、103、104，先设置 `EndpointChoices choices;` 和 `choices[RoutePatternId{1}].first = LineStopId{103};`，再调用 `previewCancelStop(LineStopId{101}, choices)`。新起点必须属于原路径，截短后只保留 103、104。终点对应 `last`。
- 写入及预览函数返回空字符串表示成功。确认前先检查返回值和 `preview()`，再调用 `confirmRemoval()` 或 `cancelRemoval()`。新预览替换旧预览，确认或取消后原预览指针失效。
- 站点业务每次提交会核对 `version` 并执行 `validate()`。预览后若有其他业务修改，必须重新预览。当前面向单线程内存操作，直接写底层表会绕过版本检查。已有班次和运行汇总保留，未保存历史路径快照。

[可运行示例](../examples/StationServiceDemo.cpp) 使用三站双向线路。在 CLion 中直接选择 `SmartTransit.StationDemo`，或在配置好 MinGW 的项目根目录执行以下命令。

```powershell
cmake --build cmake-build-debug --target SmartTransit.StationDemo
.\cmake-build-debug\bin\SmartTransit.StationDemo.exe
```
