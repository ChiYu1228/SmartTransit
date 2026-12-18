# SmartTransit · 智能公交管理系统

## Qt 版

用 CLion 直接打开 [BusSystem](BusSystem/) 目录。新版使用 Qt Widgets 和 QGraphicsView，支持五种出行策略、单线路行驶模拟、停运影响预览和分时客流统计。[编译说明与示例操作](BusSystem/README.md) 中附有可离线使用的郑州模拟线网。

## MFC 版

C++17 单进程项目。MFC 窗口与控制台共用一套 C++ 头文件接口。站点、线路、运营和乘车查询在内存中计算，默认自动保存到文件，可以离线演示。

## 郑州线网演示

在 CLion 的程序参数填入 `--city`，或完整解压演示包后双击「郑州公交演示.cmd」。Windows x64 桌面程序静态链接 MFC 和 C++ 运行库，离线演示时保留旁边的 `examples` 文件夹即可。编译源码仍需安装 MSVC 和 MFC。示例提供 24 座车站、9 条线路、18 个方向和 236 个班次。站点取材于郑州，路号、站序、班次及维修情况为课设模拟。示例只在内存中编辑，重新启动可反复演示。

1. 08:00 从郑州站去郑州东站。综合推荐 27 分钟，快9路到金水立交后同站台转 1 路。时间优先 26 分钟，走 180 米到北站台换 8 路。少换乘 34 分钟，等 5 路直达。
2. 在「线网」将鼠标移到环6路上，观察共线路段。点击打开运行页，选择内外环。4 路经过东大街北站台时不停靠，3 路仍服务南站台。
3. 试查「会展中心 → 南阳新村」，按时间优先查看第 2 个方案。行程长于四段时可以翻页，点击路号可进入该班次。

[示例数据](examples/RiverCity.stbus) 与 [站点位置](examples/RiverCity.stbus.map) 分开。后者首行为城市名，其余各行为 `编号 x y 站名`，左上角为原点，向右 1000、向下 560 为示意范围。更改位置不会改变行车时间。程序按编号和站名匹配，文件缺失时自动安排位置。班次集中在第 1 天早高峰，其他时段可关闭「按班次」查看静态方案。

环线布局参考[郑州市公开的快速公交走廊资料](https://public.zhengzhou.gov.cn/attachment/%E9%99%84%E4%BB%B61%EF%BC%9A%E9%83%91%E5%B7%9E%E5%B8%82%E8%BD%A8%E9%81%93%E4%BA%A4%E9%80%9A6%E5%8F%B7%E7%BA%BF%E4%B8%80%E6%9C%9F%E5%B7%A5%E7%A8%8B%E7%8E%AF%E5%A2%83%E5%BD%B1%E5%93%8D%E6%8A%A5%E5%91%8A%E4%B9%A6%EF%BC%88%E5%85%A8%E6%9C%AC%EF%BC%89.pdf?E6XcQFPZ4tboY-CqVRAAEThCRrZefiynSR2_l33UwmNmU3AFNj_Do_OS4gF5WMBNYLutFq1MpY0P6miFsmrKAmZ-Pe3I=#page=99)，线路切换与站点联动参考[高德公交查询](https://ditu.amap.com/ssr/doc/busline)。全部绘制由桌面程序离线完成。

## 从这里开始

1. 在 CLion 打开本目录。用 MSVC 配置运行 `SmartTransit.Desktop`，或用 MinGW 配置运行 `SmartTransit.Console`。首次运行自动加载 8 条线路、8 个站点和 39 个班次。
2. 桌面版首页默认查询第 1 天 08:00 的「大学城 → 图书馆」。点「时间优先」看 11 分钟方案，再切回「综合推荐」比较 14 分钟方案。点方案切换地图预览，点右侧箭头或再次点选中方案查看行程。点行程中的路号可进入对应班次，点「完整站序」可查看各站台。
3. 在「运行」选择环6路，点三角形播放键或按空格，再点倍速切到 60 倍速。拖动进度条，或点击左侧站名可以跳转时刻。暂停会保留模拟时刻，点「结束模拟」退出。模拟期间会限制影响在途车辆行驶路径的改动。站台维修仍可设置，车辆沿原路通过。
4. 在「线网」查站点或路号。在「统计」切换延误和客流排序，滚轮翻页。在「管理」使用管理员账号维护站点、道路、线路、车辆和班次，或者导入导出、备份恢复。

访客和乘客均可查询。演示乘客为 `passenger`，演示管理员为 `admin`。权限在核心库中检查。启动前在运行配置的环境变量中分别设置 SMARTTRANSIT_PASSENGER_PASSWORD 和 SMARTTRANSIT_ADMIN_PASSWORD。独立示例需要管理员密码。未配置时仍可使用访客查询。控制台输入 `1` 进入乘客查询，`9` 登录，`8` 退出账号，`0` 返回或退出。输入框中的 `q` 可取消当前操作。

## 窗口操作

- 点起点或终点，在侧栏输入部分站名或编号，按 ↑、↓ 选中，回车确认。也能直接在地图上点站。搜索班次时可输入发车时间或车辆编号。
- 查看地图时，按 Tab 或点「展开地图」收起侧栏。再次按 Tab 可恢复。Esc 退出当前选择或返回上一层。滚轮在地图上缩放，在列表上滚动。
- 点「运行」页的线路、方向、发车班次可分别切换。按空格播放或暂停，进度条支持拖动。切换线路会退出原班次的模拟。
- 在「管理」登录管理员。选「站点管理 → 维修与恢复 → 单个站台」，选维修或恢复，再搜索“东大街”。有多个匹配时点明南站台或北站台再确定。Esc 取消本次输入。使用 `--city` 可在内存里练习，不改动日常存档。

## 启动与存档

CLion 的运行配置可填写以下程序参数。用 `--demo` 练习增删改时不会改动日常存档。

| 参数 | 行为 |
| --- | --- |
| 无参数 | 自动保存到可执行文件旁的 `data/SmartTransit.stbus`，不同构建目录各有一份 |
| `--demo` | 从示例开始，仅在内存中运行。主动导出和备份仍会写文件 |
| `--city` | 加载程序旁的 `examples/RiverCity.stbus`，只在内存中演示郑州线网 |
| `--showcase` | 仅控制台可用。打印内置示例的乘车方案和统计后退出 |
| `--file "D:\Bus\city.stbus"` | 显式指定存档，可供两个前端先后打开 |
| `--empty` | 新存档从空表开始。已存在的存档保留原数据 |
| `--mysql` | 在 Windows 上使用 MySQL ODBC 存档 |

快捷备份放在程序旁的 `data/backup.stbus`。导入、恢复和重置会替换当前全部业务数据，确认前可先导出。只有业务表和编号进度需要落盘，运行索引、图和临时查询结果从记录生成。

**可选 MySQL 模式**使用已配置的 x64 MySQL ODBC 数据源和独立课程库。在本机环境变量 `SMARTTRANSIT_MYSQL` 中提供完整的连接字符串，例如已配置好连接信息的 `DSN=SmartTransit;`。不要将真实凭据写进代码。首次连接需要建表权限。程序会在所选库建立一张 `smarttransit_snapshot` 表，通过 `slot`、`revision`、`payload` 保存一份包含 13 张内存表的快照。保存会核对版本，在事务内回读比对，持久化成功才替换内存数据。连接失败时会提示错误，数据源由启动参数明确选择。

## 在 CLion 里配置

| 工具链 | 可用目标 | 构建目录示例 |
| --- | --- | --- |
| MinGW + Ninja | Core、Console | `cmake-build-debug` |
| MSVC x64 + MFC + Ninja | Core、Console、Desktop | `cmake-build-msvc-debug` |

桌面版需要单独的 MSVC 配置。保留原来的 MinGW 配置，两个编译器各用一个构建目录。

1. 在 **设置 → 构建、执行、部署 → 工具链** 添加 Visual Studio，选带 MFC 的安装实例和 x64 架构。本机带 MFC 的实例是 Visual Studio 18 Insiders。
2. 在 **设置 → 构建、执行、部署 → CMake** 添加 `MSVC Debug`，选择上一步的工具链、Ninja、Debug 和 `cmake-build-msvc-debug`。CMake 选项可填 `-DSMARTTRANSIT_BUILD_DESKTOP=ON` 以显式检查 MFC。
3. 加载完毕后选择 `SmartTransit.Desktop` 运行。客户区使用 CDC 绘制线路图与行程。

使用 Ninja 时，可执行文件在对应构建目录的 `bin` 下。如果从 MSVC 开发者命令提示符首次配置，先运行 `chcp 65001`，让 Ninja 正确识别中文编译器的头文件依赖。

## 代码入口

- [公共头文件](Core/include/SmartTransit/SmartTransit.h) 提供 `createSmartTransit()` 创建空白实例，也可用 `openSmartTransit(options)` 加载示例或存档。调用方持有 `ISmartTransit`。接口、返回类型和数据对象分别放在 `Interface`、`Types` 和 `DTO`。
- [Bootstrap.cpp](Core/src/Bootstrap.cpp) 负责组装核心对象。[TransitApplication.cpp](Core/src/Application/TransitApplication.cpp) 负责应用层调用。应用版本来自根目录的 CMake 项目版本，`Response<T>::version` 是本次访问的公交数据版本。
- [Client](Client) 共享输入流程和业务菜单。[Console/main.cpp](Console/main.cpp) 是控制台入口。[Desktop/App.cpp](Desktop/App.cpp) 管理 MFC 生命周期，[MainFrame.cpp](Desktop/MainFrame.cpp) 负责处理窗口操作与调用业务接口。

## 答辩时怎么讲桌面交互

先演示点站查路线，再演示车辆经过维修站。沿着下面两条调用顺序就能区分图算法、模拟时钟和界面绘制。

- **选站与查路线**　[SidePanel.cpp](Desktop/SidePanel.cpp) 用 MFC 的 `CEdit` 接收输入。`matches_` 只保存匹配到的行号。选中后通过行号取回站点 ID，交给 [MainFrame.cpp](Desktop/MainFrame.cpp) 的 `plan()` 调用 `planJourney`。[JourneyView.cpp](Desktop/JourneyView.cpp) 负责列方案、画时间线。
- **播放与定位**　[Controls.cpp](Desktop/Controls.cpp) 用同一个 `OnTimer` 触发画面更新，`stepAnimations` 按真实经过的毫秒数推进模拟。整秒交给核心库二分定位，余下的毫秒用于帧间插值。暂停后保留时刻，恢复时重新计时。
- [RouteView.cpp](Desktop/RouteView.cpp) 将 `tripPosition` 返回的路段下标和路段进度交给 [MapView.cpp](Desktop/MapView.cpp)。`along` 按折线累计长度取点，因此转弯时车标仍贴着路线。侧栏按相邻停靠的时刻显示进度，快线经过的道路点不单列为站。
- [CityMap.cpp](Desktop/CityMap.cpp) 维护示意坐标与道路折线。线路与站序来自业务数据。示例站位、街区和河道为示意布局，新站自动选择空位。地图不使用真实地理坐标，图上长度不参与计费和路线计算。切换路线后按道路包围盒取景，滚轮围绕鼠标缩放，拖动可平移，右下角四角图标复位。点击左侧运行站名时，时钟和地图一起定位。
- [Pages.cpp](Desktop/Pages.cpp) 安排导航、侧栏和地图。[Canvas.cpp](Desktop/Canvas.cpp) 把控件位置和点击范围按相同比例换成像素。先在内存 CDC 上用 GDI+ 绘制文字和线条，再整张复制到窗口，避免画到一半就显示。
- 每次加载线网时，街区底图只绘制一次。车辆播放时，如果取景和线路没变，就复用静态线路图和站点点击范围，单独更新车标。收起侧栏时，宽度按 `3t² − 2t³` 从起点过渡到终点，`t` 是已经过的时间占比。窗口动画只改变显示。

### 管理页和控制台怎么共用命令

[Client.h](Client/Client.h) 的 `Option` 包含业务编号和显示名称。控制台列出编号供输入，桌面版显示按钮或可筛选的列表。筛选只改变行号，提交时取出原编号。例如东大街北站台排在筛选结果的第二行，实际提交的是它自己的站台编号。

管理页通过 [InputDialog.cpp](Desktop/InputDialog.cpp) 复用编辑框。每次 `read` 或 `select` 等待一次输入，MFC 继续处理重绘和键盘消息。按确定或取消后，原命令接着执行。维修、恢复和权限校验仍由核心库处理，撤站等操作仍需按原流程确认。

## 乘客路径规划

在 CLion 中运行 [SmartTransit.JourneyDemo](examples/JourneyDemo.cpp)，比较大学城到图书馆的三条路线。先看 08:05 到人民广场南站台和 08:06 到北站台的区别，再看切换偏好、站台维修、班次取消如何影响推荐。

[复习指南](docs/JourneyPlanner.md) 按断点顺序讲解邻接表、多标签松弛、二分查找、小顶堆和前驱回溯。[调用指南](docs/PublicAPI.md#乘客路径规划) 给出 `planJourney` 的线路估算和按班次查询两种用法。

## 运营和车辆模拟

在 CLion 里运行 [SmartTransit.OperationDemo](examples/OperationDemo.cpp)，可以看到排班冲突整批退回、重新分配车辆、登记延误与取消、查询客流，以及按时间定位车辆。四个业务示例都按需构建，MinGW 和 MSVC 配置均可运行。

在运行配置的程序参数中填 `--interactive`。输入 `07:10`，001 号车位于人民广场与图书馆中点，示意图坐标为 `(160, 90)`。依次输入 `x2`、`+30`，模拟时间走到 07:11，坐标变为 `(160, 120)`。可用 `pause` 和 `resume` 暂停与恢复推进，输入 `q` 退出。示例由命令推进时间。

[运营和车辆模拟](docs/PublicAPI.md#运营和车辆模拟) 给出了从线路到排班的最短示例。[全线图定位](docs/PublicAPI.md#全线图定位) 说明如何把二分查找得到的路段位置转换为绘图坐标。控制台示例输出坐标，桌面版的 [RouteView.cpp](Desktop/RouteView.cpp) 将位置画在线路上。

## 公共接口与线路编辑

**在 CLion 里运行 `SmartTransit.LineDemo`**，可以看到普通线与快线共享路段、修改道路后同步更新、选择平行走向、预览新增停靠，以及在旧道路中间增设站台的过程。

[调用指南](docs/PublicAPI.md) 汇总了 [ISmartTransit](Core/include/SmartTransit/Interface/ISmartTransit.h) 的操作和返回值。[线路示例](examples/LineDemo.cpp) 和 [站点示例](examples/StationServiceDemo.cpp) 都只使用公共头文件。调用方保留同一份 `createSmartTransit()` 的返回对象，不要每次操作都新建实例。

## 内存建表

[内存表设计](docs/TransitTables.md) 列出了 13 张表的字段、主外键、站序和跨日运营规则。创建一份 [TransitTables](Core/src/Domain/TransitTables.h) 即可得到空表。以哈希表管理主键，按批次检查跨表关系。

[独立示例](examples/TransitTablesDemo.cpp) 展示夜班线路、按停靠编号反查站名和修改副本后的校验。正式前端通过公共接口操作这些表，具体校验规则封装在核心库。

## 站点业务演示

在 CLion 里选择 `SmartTransit.StationDemo` 运行[站点示例](examples/StationServiceDemo.cpp)。它按需构建，使用独立的内存数据，展示单侧站台维修、整站重开、撤站预览和仅取消上行停靠。

[StationService.h](Core/src/Domain/Station/StationService.h) 负责站点业务。[站点维护和撤站规则](docs/TransitTables.md#站点维护和撤站) 说明两层维护状态、线路接续和预览确认的区别。

## 编号和顺序表

[Id.h](Core/include/SmartTransit/Types/Id.h) 中的编号是不同的 C++ 类型。用 `StationId{101}` 显式构造，用 `.value` 取原始数值。默认值 0 表示未分配，可用 `isValid()` 判断。

[SeqList.hpp](Core/src/DataStructure/SeqList.hpp) 只在 Core 内部使用。底层用 `std::vector` 存储元素，长度、容量和对象生命周期都由它管理。插入时从表尾向前交换，删除时向左移位，查找时从指定下标开始逐个比较。

以下示例可在配置了 `Core/include` 和 `Core/src` 两个头文件搜索路径的独立源文件中运行。

```cpp
#include <SmartTransit/Types/Id.h>
#include "DataStructure/SeqList.hpp"
#include <cassert>

int main()
{
    using namespace smarttransit;

    SeqList<StationNodeId> stops{StationNodeId{7}, StationNodeId{9}, StationNodeId{7}};
    assert(stops.find(StationNodeId{7}) == 0);
    assert(stops.find(StationNodeId{7}, 1) == 2);

    auto draft = stops;
    draft.insert(1, StationNodeId{8});
    assert(draft[1] == StationNodeId{8});
    assert(stops[1] == StationNodeId{9});  // 修改副本，原站序保持不变。
}
```

下标从 0 开始。`insert` 允许在 `size()` 处追加，`at`、`[]`、`erase` 要求下标小于 `size()`，越界抛出 `std::out_of_range`。`find` 未命中返回 `std::nullopt`。`clear` 保留容量。复制和移动使用编译器为顺序表生成的默认操作。复制后的两张表拥有独立的元素存储。

## 按主键增删改查

[HashTable.hpp](Core/src/DataStructure/HashTable.hpp) 用 `vector` 存放桶，每个桶是一条 `list`。整数、字符串等键默认使用 `std::hash`。强类型编号传入 [Id.h](Core/include/SmartTransit/Types/Id.h) 中的 `hashId`，也可传入签名为 `std::size_t(const Key&)` 的普通函数。相等的键应始终得到相同的哈希值。

以下示例用站点编号作主键，以站名作记录，所有操作只发生在内存中。

```cpp
#include <SmartTransit/Types/Id.h>
#include "DataStructure/HashTable.hpp"
#include <iostream>
#include <string>

int main()
{
    using namespace smarttransit;
    HashTable<StationId, std::string> stations(hashId);
    stations.insert(StationId{101}, "大学城");
    stations.insert(StationId{117}, "广场");
    stations.insert(StationId{133}, "火车站");

    stations.update(StationId{117}, "人民广场");
    if (const auto* name = stations.find(StationId{117})) {
        std::cout << *name << '\n';  // 人民广场
    }
    stations.erase(StationId{117});
    std::cout << stations.size() << '\n';  // 2
}
```

- `insert` 遇到重复主键返回 `false`，原记录保持不变。`update` 和 `erase` 找不到主键时也返回 `false`。
- `find` 返回只读指针，未命中返回 `nullptr`。删除该记录、清空、替换或销毁表后，原指针失效。只判断是否存在时用 `contains`。
- 初始有 16 个桶。101、117 和 133 除以 16 的余数都是 5，在同一条链中逐个比较编号。插入第 17 个不同的键时，`rehash()` 将桶数翻倍到 32。此时 101 和 133 仍在 5 号桶，117 会分到 21 号桶。

## 双端循环队列

[ArrayDeque.hpp](Core/src/DataStructure/ArrayDeque.hpp) 用循环下标表示队首和队尾。`frontIndex()` 是队首下标，`rearIndex()` 是下次尾插的位置，计算式为 `(front + count) % capacity`。读取队尾元素用 `back()`，它取的是 `rear` 的前一格。

| 操作 | 队列从头到尾 | 容量 | front | rear | count |
| --- | --- | ---: | ---: | ---: | ---: |
| 创建 `ArrayDeque<int> q(4)` | 空 | 4 | 0 | 0 | 0 |
| 依次尾插 1、2、3、4 | 1、2、3、4 | 4 | 0 | 0 | 4 |
| `popFront()` | 2、3、4 | 4 | 1 | 0 | 3 |
| `pushBack(5)` | 2、3、4、5 | 4 | 1 | 1 | 4 |
| `pushBack(6)` | 2、3、4、5、6 | 8 | 0 | 5 | 5 |
| `pushFront(1)` | 1、2、3、4、5、6 | 8 | 7 | 5 | 6 |
| `popBack()` | 1、2、3、4、5 | 8 | 7 | 4 | 5 |

队空和队满时都可能出现 `front == rear`。此时 `count == 0` 表示队空，`count == capacity` 表示队满。尾插 5 后数组按下标存放为 `[5, 2, 3, 4]`。再尾插 6 时先把容量翻倍，从下标 1 开始依次搬入 2、3、4、5，再追加 6。

- `pushBack` 配合 `popFront` 实现先进先出，适用于 BFS。两次操作都在同一端时实现后进先出。
- 0-1 BFS 在距离变短时，将经过 0 权边的状态放到队首，经过 1 权边的状态放到队尾。
- `popFront` 和 `popBack` 返回移出的元素。空队列读取或弹出元素会抛出 `std::out_of_range`。`clear` 保留容量。

## 小顶堆

[MinHeap.hpp](Core/src/DataStructure/MinHeap.hpp) 用 `std::vector` 按层存放完全二叉树。对下标 `i`，父节点为 `(i - 1) / 2`（根除外），左、右孩子分别为 `2 * i + 1` 和 `2 * i + 2`。父节点的值不大于它的孩子，数组整体无需有序。

```cpp
#include "DataStructure/MinHeap.hpp"
#include <iostream>

int main()
{
    smarttransit::MinHeap<int> minutes({5, 9, 7, 13, 12, 10});
    minutes.push(3);
    std::cout << minutes.pop() << '\n';  // 3
    std::cout << minutes.top() << '\n';  // 5
}
```

- 上浮 `siftUp`。插入的 3 先和父节点 7 交换，再和 5 交换，成为新的堆顶。
- 下沉 `siftDown`。弹出 3 时，末尾的 7 补到根上。左右孩子分别为 9 和 5，选出较小的 5 与 7 交换。此时 7 只剩一个左孩子 10，满足堆序，停止下沉。
- 批量建堆为 O(n)，查看堆顶为 O(1)，插入的均摊时间和弹出的最坏时间均为 O(log n)。空堆调用 `top()` 或 `pop()` 会抛出 `std::out_of_range`。

默认用 `std::less<T>` 让较小的值优先。存放公交候选状态时，可通过 `MinHeap<State, EarlierArrival>` 指定比较器，让预计到达时间更早的状态先出堆。若相同时间需要固定顺序，可在比较器中继续比较站台编号。

## 有向图的邻接表

[AdjacencyGraph.hpp](Core/src/DataStructure/AdjacencyGraph.hpp) 用 `std::vector<VertexNode>` 保存顶点数组。每个顶点包含自己的数据和一条 `std::list<Arc>` 出边链表。边的起点由它所在的链表确定，边节点保存图内编号 `id`、终点下标 `to` 和业务数据 `data`。

例如从北门到东站台有楼梯和坡道两条通道，返回北门的通道单独记录。沿着同一条链表向后读，看到的是同一起点的不同选择。

```text
顶点数组                出边链表
[0] 北门   (编号 41) →  [边1，终点1，楼梯 60秒] → [边2，终点1，坡道 90秒]
[1] 东站台 (编号 72) →  [边3，终点0，坡道 95秒]
```

```cpp
#include <SmartTransit/Types/Id.h>
#include "DataStructure/AdjacencyGraph.hpp"
#include <iostream>
#include <string>

struct Passage {
    std::string name;
    int seconds;
};

int main()
{
    using namespace smarttransit;
    AdjacencyGraph<StationNodeId, Passage> graph;
    auto gate = graph.addVertex(StationNodeId{41});
    auto platform = graph.addVertex(StationNodeId{72});

    auto stairs = graph.addEdge(gate, platform, {"楼梯", 60});
    auto ramp = graph.addEdge(gate, platform, {"坡道", 90});
    graph.addEdge(platform, gate, {"坡道", 95});

    graph.updateEdge(gate, ramp, {"坡道", 85});
    graph.removeEdge(gate, stairs);
    for (const auto& arc : graph.outgoing(gate)) {
        std::cout << graph.vertex(arc.to).value << ' '
                  << arc.data.name << ' ' << arc.data.seconds << '\n';  // 72 坡道 85
    }
}
```

- `addVertex` 每次追加一个顶点，返回图内下标。业务编号保存在顶点数据里，`findVertex` 按值返回第一个匹配的下标。步行图可用 `StationNodeId`，运行图可用 `LineStopId` 区分重复停靠。
- `addEdge` 只加一条有向边，允许平行边和自环。`updateEdge`、`removeEdge` 按起点下标和边编号定位，链表中找不到该边时返回 `false`。顶点下标越界会抛出 `std::out_of_range`。
- `removeVertex` 同时清理入边和出边，并修正后续顶点的下标。删除后应重新取得受影响的下标，持久化时使用业务编号。结构变动后也应重新获取顶点和链表的引用。
- 从已知起点添加边为 O(1)，遍历、按编号修改或删除出边为 O(出度)。删除顶点为 O(V + E)，图占用 O(V + E) 空间。路径算法可以根据目标从边数据中选择权重。

## 数据结构的实现原则

优先用标准库处理内存、扩容和对象生命周期。手写课设要展示的算法，让代码能直接说明每一步如何改变数据。

- 哈希表可以用现成容器存放桶和链，自己实现冲突处理和重哈希。
- 循环双端队列可以用数组或 `std::vector` 存储元素，自己维护队首、队尾和下标回绕。
- 图使用顶点数组与出边链表，自己维护邻接关系。公交建图、遍历和路径规划由图外的模块负责。
- 小顶堆用 `std::vector` 存储元素，自己实现上浮和下沉。

## 核心库的内部边界

`Core/src` 为核心库内部目录，两个前端都通过公共头文件调用功能。

| 目录 | 职责 |
| --- | --- |
| `DataStructure` | 已实现顺序表 `SeqList<T>`、哈希表 `HashTable<Key, Value>`、双端循环队列 `ArrayDeque<T>`、小顶堆 `MinHeap<T>` 和邻接表图 `AdjacencyGraph<Vertex, Edge>` |
| `Application` | 公开 C++ 接口的实现，处理草稿、返回值和操作版本 |
| `Domain` | 内存表与关系校验，站点维护、道路匹配、线路编辑、撤站接续、排班校验、车辆定位和乘客路径规划 |
| `Ports` | 应用层需要的存储接口 |
| `Infrastructure/MySQL` | 使用 ODBC 读写快照，执行事务和版本校验 |
| `Infrastructure/File` | 13 张表的序列化、文件读写、备份与恢复 |
| `Common` | 核心库内部共用的基础类型和工具 |

新增实现文件时，将它加入所属模块的 `CMakeLists.txt`。公共头文件中保持标准 C++ 类型，MFC 字符串在桌面端转换，数据库驱动类型留在存储实现内。
