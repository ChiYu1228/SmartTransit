# 智能公交公共接口

两个前端都包含 `<SmartTransit/SmartTransit.h>` 并链接 `SmartTransit.Core`。同一个 `createSmartTransit()` 实例共享数据、版本和删除预览。新实例从空表开始。在 CLion 中可分别运行 [站点](../examples/StationServiceDemo.cpp)、[线路](../examples/LineDemo.cpp)、[运营](../examples/OperationDemo.cpp) 和 [乘车查询](../examples/JourneyDemo.cpp) 四个示例。

## 建一条普通线路

```cpp
#include <SmartTransit/SmartTransit.h>
#include <iostream>
#include <stdexcept>

using namespace smarttransit;

template <typename T>
T take(const Response<T>& result)
{
    if (!result.ok()) throw std::runtime_error(result.message);
    return *result.data;
}

int main()
{
    auto app = createSmartTransit();
    take(app->login("admin", password));  // 仅本地课设演示使用，访客只有查询权限
    auto campus = take(app->addStation("大学城"));
    auto library = take(app->addStation("图书馆"));
    auto a = take(app->addNode(campus, NodeKind::Platform, "东站台"));
    auto b = take(app->addNode(library, NodeKind::Platform, "西站台"));
    take(app->addRoad({a, b, 2400, 360, "大学路"}));

    auto draft = take(app->editLine());
    draft.number = "1路";
    draft.fareCents = 200;
    draft.patterns.push_back({RouteDirection::Outbound, {{a}, {b}}});
    auto line = take(app->saveLine(draft));
    std::cout << line.line.number << " " << line.patterns[0].distanceMeters << " 米\n";
}
```

预期输出为 `1路 2400 米`。公共接口中的字符串为 UTF-8。示例用异常简化演示，前端可以直接检查 `ok()`、`code` 和 `message`，仅在成功时读取 `data`。公交数据操作还返回对应的 `version`。

## 方法速查

详细签名见 [ISmartTransit.h](../Core/include/SmartTransit/Interface/ISmartTransit.h)。每次读取返回独立的值，前端不持有哈希表指针。

| 业务 | 调用 | 约定 |
| --- | --- | --- |
| 身份与概览 | `login`、`logout`、`networkStats` | 访客和乘客只读。管理员可以维护数据，切换身份时丢弃待确认的删除预览 |
| 存档与恢复 | `exportData`、`importData`、`resetDemo` | 管理员导出完整存档。导入和恢复示例须传入最近查询返回的数据版本 |
| 模拟时钟 | `setSimulationTime` | 播放时传入模拟时间，传 `std::nullopt` 结束模拟并解除行驶保护 |
| 应用版本 | `systemInfo` | 与数据版本独立 |
| 站点 | `addStation`、`getStation`、`searchStations`、`renameStation` | 同名站按编号区分，空关键字查全部 |
| 站台和出入口 | `addNode`、`nodesAt`、`renameNode`、`removeNode` | 只允许删除未被引用的节点 |
| 临时维修 | `setStationMaintenance`、`setPlatformMaintenance` | `true` 暂停，`false` 恢复。整站重开不覆盖单个站台的维护状态 |
| 单向步行通道 | `addWalk`、`walksFrom`、`updateWalk`、`removeWalk` | 只有两端都开放时可用。允许平行通道 |
| 永久撤销 | `previewRemoveStation`、`previewCancelStop`、`confirmRemoval`、`cancelRemoval` | 整站用 `StationId`，仅取消一次停靠用 `LineStopId`。后两项传入预览中的 `ticket` |
| 单向道路 | `addRoad`、`roads`、`updateRoad`、`removeRoad`、`splitRoad` | 维护正数米和秒。更新时保留端点，使用中的道路不能直接删除 |
| 选路和反查 | `roadChoices`、`linesUsingRoad`、`linesAt` | 分别按两站台查走向、按道路查经过线路、按站点查停靠线路。`linesAt(id, true)` 排除没有开放站台的线路 |
| 新建、查看和删除线路 | `editLine`、`getLine`、`searchLines`、`removeLine` | 新建时省略编号，编辑传 `LineId`。删除传线路编号和最近读取的版本，仍有关联运营计划时拒绝 |
| 修改草稿 | `insertStop`、`eraseStop`、`moveStop`、`appendReverse` | 返回修改后的副本，路径和停靠下标从 0 开始。可保留原副本撤销 |
| 整体保存 | `previewLine`、`saveLine` | 同一份草稿先预览再保存。只有保存成功才递增版本 |
| 车辆 | `addVehicle`、`getVehicle`、`searchVehicles`、`updateVehicle`、`removeVehicle` | 自编号唯一，搜索支持部分匹配。有班次引用的车辆不能删除 |
| 运营计划 | `editServicePlan`、`saveServicePlan`、`servicePlans`、`removeServicePlan` | 计划和时段一起保存。列表可按运行路径筛选。删除传计划编号和读取时的版本 |
| 批量排班 | `generateTrips`、`saveTrips` | 按计划和运营日生成草稿，指定车辆后整批保存，按传入顺序返回班次编号 |
| 单趟调整 | `addTrip`、`getTrip`、`tripsOnDay`、`updateTrip`、`removeTrip` | 按运营日查班次可选填路径编号，按计划发车时间排序。已有运行记录的班次不能直接改排或删除 |
| 运行记录 | `saveRunRecord`、`getRunRecord`、`removeRunRecord` | 按班次编号新增或覆盖汇总。查询和删除用运行记录编号 |
| 运营查询 | `runRecords`、`operationStats` | 按运营日查询，可选填线路编号。记录默认按计划发车顺序，支持按延误秒数或上车人次降序 |
| 全线图与车辆定位 | `routeProfile`、`tripPosition` | 前者按运行路径读取全线，后者按班次编号和模拟时刻查询位置 |
| 乘客路径规划 | `planJourney` | 按起终站和出行偏好返回有不同优势的乘车方案，可指定出发时刻与具体站内节点 |

## 线路如何引用道路

[线路草稿](../Core/include/SmartTransit/DTO/Line.h) 中每个 `StopDraft` 保存站台编号，以及从本次停靠到下一次停靠的有序路段编号 `roads`。普通路径末站留空。环线末站需连接首站。多次经过同一站台时，用不同的停靠记录区分。

1. 只有一条行驶路径时，`roads` 留空即可自动匹配。明确指定时，系统检查方向、连续性和两端站台。
2. 有多条路径时，保存返回 `AmbiguousRoadPath`。调用 `roadChoices(a, b)` 后，可把选中的 `paths[i].roads` 赋给前一站的 `roads`。候选按有向路段编号顺序搜索，最多返回 8 条简单路径，`more` 标识是否还有其他走向。需要时可用 `roads()` 自行指定完整顺序。
3. 道路不连通时返回 `NoRoadPath`。补齐道路后重新读取草稿。反向草稿清空原方向的道路选择，管理员可以改用对向站台。
4. 在原路中间新设站台可以调用 `splitRoad(old, via, metersToVia, secondsToVia)`。只传从原起点到新站台的米数和秒数，另一段按原总量相减。旧编号被替换成返回的两个新编号，所有经过线路保持原停靠名单和原总量。实际改道需另建道路。

## 运营和车辆模拟

接在上面两站线路示例的 `main()` 结束前。大学城到图书馆用时 360 秒，001 号车计划 07:00 发车，晚发 180 秒。到 07:06 时实际已行驶 180 秒，输出 `0.5`。

```cpp
    auto bus = take(app->addVehicle("001", 60));
    auto plan = take(app->editServicePlan());
    plan.patternId = line.patterns.at(0).id;
    plan.weekday = 1;
    plan.periods.push_back({7 * 3600, 7 * 3600 + 600, 600});
    plan = take(app->saveServicePlan(plan));

    auto batch = take(app->generateTrips(plan.id, 1));
    batch.trips.at(0).vehicleId = bus;
    auto ids = take(app->saveTrips(batch));
    take(app->saveRunRecord({ids.at(0), 180, 35, false}));

    SimulationClock clock;
    clock.seek(1, 7 * 3600 + 6 * 60);
    auto position = take(app->tripPosition(ids.at(0), clock.now()));
    std::cout << position.progress << '\n';
```

- **时段**用运营日零点起的秒数表示，左闭右开。第 1 天为周一。上例的时段为 07:00 至 07:10，每 10 分钟一趟，因此只生成 07:00。次日 00:30 可写作 `24 * 3600 + 1800`。编辑已有时段时保留其编号，新增时段用默认编号。
- **排班**只生成该路径尚未安排的计划发车点。每批最多 1,000 趟，`more` 为真时，保存后再次生成。一个班次对应一辆车，分配车辆由调用方完成。任何一趟冲突都会保留原数据。
- **运行记录**中，`delaySeconds` 可正可负，`boardings` 是累计上车人次。取消班次时上车人次必须为 0。取消保留原发车点，释放车辆。删除记录会恢复计划时刻并复查冲突。查询统计时，已取消的班次计入总班次和已记录数，单独统计取消数。
- **时间轴**从第 1 天零点起算，`SimulationClock::at(day, seconds)`、实际出发与到达时间、下一站预计到达时间使用同一基准。[模拟时钟](../Core/include/SmartTransit/Types/SimulationClock.h) 由调用方用 `advance(seconds)` 推进。倍速只作用于推进，暂停时仍可用 `seek(day, seconds)` 跳转。

## 全线图定位

1. 选中一条运行路径，缓存 `auto route = app->routeProfile(patternId);`。确认 `route.ok()` 后，按 `route.data->points` 的顺序给每个点分配一个 `desktop::DiagramPoint`。快线途经点也占一个位置，环线最后一个点回到首站。相同站台可出现多次。
2. 每次更新调用 `auto sample = app->tripPosition(tripId, clock.now());`。核心用累计时间二分查找最近到达的物理点。路段内的 `progress` 从 0 开始，正好到下一点时下标前进。查询下一开放站直接读 `nextStop`。已取消班次的状态为 `Cancelled`，没有坐标。
3. 检查两个响应的 `ok()` 和 `version`。数据版本改变时重新读取全线并核对布局。同一版本下每次刷新只需查询班次位置。用 [desktop::vehiclePoint(route, layout, sample)](../Desktop/RouteGeometry.h) 做线性插值，返回空值时跳过绘制。站点和车辆共用一套缩放、平移参数，交给 CDC 绘制前再取整。

例如快线 A → C 沿道路 A → B → C 行驶。到 B 时，`pointIndex` 为 1，`stopIndex` 仍为 0，状态为 `Passing`。用物理点下标画车，车辆就会在 B 转弯。站台维修同样保留行驶轨迹，`nextStop` 会跳过无法上下客的站台。

[四站示例](../examples/OperationDemo.cpp) 提供了一组折线坐标，和前面的两站代码使用不同数据。当前每段按匀速模拟，一趟环线行驶一圈，暂不计停站和空车调度时间。

## 乘客路径规划

接在前面运营示例的 `main()` 结束前，复用已有的 `campus` 和 `library`。线路用时为 360 秒，实际发车比 07:00 晚 180 秒。下例输出 `360 540`，第二项包含等车时间。

```cpp
    JourneyQuery query{campus, library};
    auto estimates = take(app->planJourney(query));
    query.departure = SimulationClock::at(1, 7 * 3600);
    query.preference = RoutePreference::Fastest;
    auto plans = take(app->planJourney(query));
    if (!estimates.empty() && !plans.empty()) {
        std::cout << estimates.front().totalSeconds << ' '
                  << plans.front().totalSeconds << '\n';
    }
```

- **查询模式**。省略 `departure` 时只看当前线路和通道，等待为零。填写后仅考虑已排班且未取消的车辆，0 表示第 1 天零点。不会根据每周运营计划自动补车，也不会在无车时自动切回估算。
- **起终点**。仅指定站点时，从任一开放站台出发，到任一开放站台结束。可用 `fromNode`、`toNode` 指定具体站台或出入口。中途换站台始终要有相应方向的开放步行通道。起点已经满足终点条件时，返回一条耗时为 0、分段为空的方案。
- **返回值**。检查 `ok()` 后再访问结果。起终站不存在、节点归属错误、偏好无效或时刻为负会报错。合法查询无解时列表为空。首项为当前偏好的推荐方案，后续方案各有取舍。三项指标完全相同的路线保留一种。
- **展示**。按 [Journey.h](../Core/include/SmartTransit/DTO/Journey.h) 的 `legs` 顺序显示乘车和步行，`points` 包含两端。每段先等 `waitSeconds`，再用 `durationSeconds` 行进。实际总时间为 `totalSeconds`，有出发时刻时还会给出 `arrival`。用 `cost` 排序，不能用它预测到站时间。
- **更新**。每次查询都按当前已提交的道路、停靠、维护和班次信息建图，读取不会更改版本。界面可在数据版本、出发时间或查询条件变化时重新调用。权重、案例和调试顺序见 [复习指南](JourneyPlanner.md)。

## 保存与冲突

- `editLine(id)` 保留原方向、停靠编号和已选路段。新增方向或停靠时编号留为 0。预览中临时分配的编号以保存结果为准。
- 一份草稿可以同时含上下行、环线等多条路径。每条路径提交时至少有两次停靠。若任何方向失败，不会写入其他方向。放弃草稿无需提交。
- 使用全局数据版本。编辑或删除预览期间，任何已提交的数据变化都会让旧草稿或旧预览失效。遇到 `Conflict` 时重新查询并核对修改。一次只保留最新的删除预览。
- 当前为单线程内存计算，可通过 `openSmartTransit` 挂载文件或 MySQL。已发车且未到站的班次在模拟期间禁止改道，系统不存历史路径快照。基础数据结构与内部表关系见 [TransitTables.md](TransitTables.md)。
