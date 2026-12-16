# 乘客路径规划复习指南

先在 CLion 选择 `SmartTransit.JourneyDemo` 运行 [JourneyDemo.cpp](../examples/JourneyDemo.cpp)。在第一条 `app.planJourney(query)` 处打断点，从这次请求跟进核心库。请先想一个问题，**同样到人民广场，早到一分钟的人一定能先上车吗？**

## 手算一次换乘

08:00 从大学城出发。1 路和 2 路都到人民广场，1 路 08:05 到南站台，2 路 08:06 到北站台。3 路 08:07 从北站台出发。

| 到达方式 | 到达北站台 | 还能上 3 路吗 |
| --- | --- | --- |
| 1 路到南站台，沿通道走 240 米 | 08:05 + 3 分钟 = 08:08 | 已错过 |
| 2 路到北站台 | 08:06 | 还可等 1 分钟 |

如果在 08:05 写入 `visited[人民广场] = true`，就可能错过 2 路带来的机会。如果把南北站台当成同一个候车位置，又会凭空省下 3 分钟步行。解决办法是用站点表达线路之间的连接，再用搜索状态记录乘客实际所在的节点。

## 按调用顺序看分层

| 顺序 | 文件与函数 | 看什么 |
| --- | --- | --- |
| 1 | [Journey.h](../Core/include/SmartTransit/DTO/Journey.h) 和 [JourneyApi.cpp](../Core/src/Application/JourneyApi.cpp) 的 `planJourney` | 调用方传起终站、偏好和可选的时间、节点。应用层验证参数，返回独立的结果副本 |
| 2 | [PassengerNetwork.cpp](../Core/src/Domain/Routing/PassengerNetwork.cpp) 的 `buildRides`、`buildWalks`、`buildTimetable` | 在已提交的运营数据上建乘车图、步行图和按实际发车时刻排列的班次表 |
| 3 | [JourneyPlanner.h](../Core/src/Domain/Routing/JourneyPlanner.h) 的 `SearchState` | 一次到达的节点、可续乘的停靠、班次、时刻、步行距离、上车次数和前驱 |
| 4 | [JourneyPlanner.cpp](../Core/src/Domain/Routing/JourneyPlanner.cpp) 的 `search`、`expand`、`relax` | 弹出代价小的标签，尝试步行或乘车，再决定哪些到达方式值得保留 |
| 5 | [JourneyResult.cpp](../Core/src/Domain/Routing/JourneyResult.cpp) 的 `restore`、`results` | 从终点逆向回溯，合并连续乘车区间，最后按当前偏好排序 |

### 图怎么存

- 主图是 [AdjacencyGraph](../Core/src/DataStructure/AdjacencyGraph.hpp) 的 `AdjacencyGraph<StationId, TransitEdge>`。从大学城到人民广场的 1 路、2 路是两条平行边。边保存路径和两次停靠的编号。站台从停靠记录反查，时间取累计时间之差。
- 步行图以 `StationNodeId` 为顶点，边引用已有的单向通道。南站台到北站台有边，并不意味着反向也有边。只有两端开放的通道可用。
- [HashTable](../Core/src/DataStructure/HashTable.hpp) 将业务编号映射为图内下标。站点编号可能有空缺，不能直接当数组下标。
- 快线通过的道路点只贡献行驶时间。临时维修的停靠仍保留在乘车图上，允许坐原车经过，禁止在这里上下车和换乘。

### 从普通最短路到多标签搜索

一条标签就是一次到达方式。对比常见的 Dijkstra 写法，可以这样读代码。

| 课本写法 | 项目中的对应物 | 为什么这样改 |
| --- | --- | --- |
| `dist[v]` | `labels_[nodeId]` 保存多个状态下标 | 到得早、少换乘、少步行可能各有优势 |
| `visited[v]` | 每个状态自己的 `active` | 一条到达方式被替代，不代表整个站点都不用再看 |
| 松弛一条边 | `expand` 算候选，`relax` 与同组旧标签比较 | 只有后续乘车条件相同的状态才可直接比较 |
| 取当前最小值 | [MinHeap](../Core/src/DataStructure/MinHeap.hpp) 的 `pop()` | 堆中保存代价和状态下标，过期项弹出后跳过 |
| `prev[v]` | [SeqList](../Core/src/DataStructure/SeqList.hpp) 中每个状态的 `previous` | 同一站的不同到达方式有各自的前驱。顺序表扩容后，下标仍可用 |
| 逆向还原路径 | [ArrayDeque](../Core/src/DataStructure/ArrayDeque.hpp) 的 `pushFront` 和 `popFront` | 从终点开始头插，再从队首取出就是正序 |

**何时可以舍弃一个状态？** 途中先要求位于同一节点，且 `continueAt` 相同。若已有方案到得不晚、上车次数不多、步行距离不长，就可以舍弃新方案。三项完全相同只需留一份。不同站台、可续乘不同车辆线路，或一条更快但另一条少走路时，需要保留各自的机会。

途中比较上车次数，是因为上过一次车和还没上车的乘客，当前换乘次数虽然都为零，下一次上车的代价却不同。到了终点无需考虑续乘，直接比较总时间、换乘次数、步行米数。

### 时间与代价分开算

实际总耗时 = 乘车时间 + 等待时间 + 步行时间。推荐代价 = 总分钟数 × 时间权重 + 换乘次数 × 换乘权重 + 步行百米数 × 步行权重。步行时间已计入总耗时，额外的步行项体现乘客对距离的偏好。

| 偏好 | 每分钟 | 每换乘一次 | 每步行 100 米 |
| --- | ---: | ---: | ---: |
| 综合推荐 `Recommended` | 1 | 5 | 1 |
| 时间优先 `Fastest` | 1 | 0 | 0 |
| 少换乘 `FewerTransfers` | 1 | 15 | 0.5 |
| 少步行 `LessWalking` | 1 | 2 | 5 |

权重是本项目的示例参数，集中放在 `weightsFor`。程序先用十分之一秒统一计分，再除以 600 得到等效分钟数。比如步行 100 米附加 1 分钟，每米就附加 6 个十分之一秒。真实时刻永远只加等待、步行和乘车用时。

| 综合排序 | 路线 | 实际用时 | 代价 |
| --- | --- | ---: | ---: |
| 1 | 2 路 → 3 路 | 6 + 1 + 7 = 14 分钟 | 14 + 5 = 19 |
| 2 | 1 路 → 步行 400 米 → 4 路 | 5 + 4 + 2 = 11 分钟 | 11 + 5 + 4 = 20 |
| 3 | 5 路直达 | 22 分钟 | 22 |

改成时间优先，第二条会排第一。改成少换乘，第三条会排第一。偏好只调整排序，没有强制直达或步行上限。

## 建议的四个断点

1. 在 `buildRides` 的 `rides_.addEdge` 处观察 `edge.fromStop` 和 `edge.toStop`。前两条线路的主图端点相同，停靠编号却不同。
2. 在 `relax` 的 `dominates(old, candidate, destination)` 处观察北站台的两种到达方式。2 路的 08:06 标签已在表中，走通道到达的 08:08 标签会被舍弃。
3. 在 `nextDeparture` 的二分循环里观察 `ready`。示例最后取消了 2 路，再查时从南站台走来已是 08:08，赶不上 08:07 的 3 路。到东站台恰好 08:09，仍可上 4 路。
4. 在 `restore` 的 `path.pushFront` 处停下，沿 `previous` 看回大学城。3 路从北站台经博物馆到图书馆有两条边，乘客只上一次车，因此输出合并成一段。

## 三道自测

- 为什么要在 `expand` 中复制 `states_[index]`？调用 `relax` 时可能追加元素。底层数组扩容后，原来的引用可能失效。
- 为什么可以只查同一方向最早赶得上的一趟车？当前模型里同一路径的各班次共享区间用时，发车早的车到后面各站也早。若将来允许各班次运行速度不同或越行，就要重新检查这条假设。
- 能直接写出普通 Dijkstra 的复杂度吗？这里同一节点可以有多个标签。单次二分查找为 O(log T)，堆插入和弹出为 O(log H)，单次松弛还需扫描所在组的标签。T 是当前路径的班次数，H 是堆中候选数。整体开销取决于实际生成的标签数，不能只按站点数估计。

完整输入、返回字段和无解处理见 [调用指南](PublicAPI.md#乘客路径规划)。
