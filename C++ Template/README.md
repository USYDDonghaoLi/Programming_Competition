# C++ 竞赛模板速查

[专项优化与开关](#专项优化与开关) · [三批升级与可选扩展](#三批升级与可选扩展) · [18 组双语新增模板](#双语新增模板) · [模卷积与形式幂级数](#模卷积与形式幂级数) · [Python 优化对照](#python-优化对照) · [Linux GCC 优化](#linux-gcc-优化) · [可选扩展](#可选扩展) · [数据结构](#数据结构) · [图论](#图论) · [离线查询与动态规划](#离线查询与动态规划) · [数学](#数学) · [字符串](#字符串) · [几何](#几何) · [读写与哈希](#读写与哈希) · [组合使用与边界条件](#组合使用与边界条件)

这里按算法合并 [Templates](../Templates/) 和 [ACL by shakayami](../ACL%20by%20shakayami/) 的相关实现，包含 78 个头文件和 2 个 C++ 源文件。表中带 `ACL/` 的文件来自后者。可以直接搜索原文件名，点击第一列打开 C++ 文件。按升级编号查找时，见 [15 项进阶接口的双语对照表](../Templates/README.md#进阶接口速查)。

## 使用约定

- 使用支持 `__int128` 和 GCC 位运算内建函数的 GCC 或 Clang，建议 `-std=c++17 -O2`。每份文件都能单独复制到 `main` 之前。也可以将本目录加到头文件搜索路径，按需写 `#include "Graph/hld.hpp"`。无需另外安装 ACL。
- 新头文件的入口在 `cp` 命名空间下，下表省略此前缀。原有的 `Hash.cpp` 和 `Unordered_map.cpp` 保留全局入口。需要把双哈希值用作哈希表键时，同时引入这两个文件。
- 下标、顶点、匹配起点、第 k 小的排名均从 **0** 开始。数组和子串默认使用 **左闭右开** `[l,r)`。题目给出 1 基闭区间 `[L,R]` 时，传入 `L-1,R`。数位 DP 的数值范围和 `Hash::CheckEqual` 仍含右端点。
- 先确认数值范围与内存上限。默认累加类型多为 `long long`，精确模式要求中间值也能放入选定类型。直线求值、整数凸包和整除求和使用 `__int128`，可直接交给 `cp::FastOutput::write_int` 输出。模板中的 `assert` 用于检查调用条件，关闭后调用条件仍须满足。

## 一次建树的剥叶模式

[HLD](Graph/hld.hpp) 和 [LCA](Graph/lca.hpp) 默认保留可重复构建的 CSR 模式。只建一次树时可显式选用 `cp::TreeBuild::peel`，边到达时只更新度数和邻居异或值。下面两种声明分别配合各自头文件使用。

```cpp
cp::HLD h(n, cp::TreeBuild::peel);
cp::LCA lca(n, cp::TreeBuild::peel);
```

- 顶点从 0 开始。用 `add_edge(u, v)` 加入 n−1 条无向边，调用一次 `build(root)`。剥叶完成后不可再加边或重新构建，HLD 的临时换根查询仍可使用。HLD 根的父节点为 −1，LCA 根的父节点为根本身。
- 两个模板都按剥叶逆序分配连续子树区间。HLD 额外保证重儿子紧随父节点。轻子树次序和同大小重儿子的选择可能改变，请使用当前实例的编号。HLD 建树 O(n)，倍增 LCA 在最大深度 D 下为 O(n log(D+2))。
- 仅需自底向上做树形 DP 时，用 [TreePeeler](Graph/topological_sort.hpp)。创建 `cp::TreePeeler t(n)`，逐条加边后调用 `auto [order, parent] = t.build(root)`。子节点在父节点之前，根在最后，根的父节点为 −1。需要严格 DFS 后序时仍用 `tree_postorder(adj, root)`。
- 需要邻边插入顺序、反复换根构造或遍历原图时保留默认模式。对照 [Python 的静态树选项](../Templates/README.md#静态树与低内存选项)。

## 公共优化与单文件用法

每份头文件可以单独复制。共享的排序和建图逻辑用宏保护，组合多个头文件时只定义一次。1～10 项保留原入口，11～15 项需要显式选择。另见 [Python 对照](../Templates/README.md#公共优化与单文件用法)。

| No. | Template | Usage |
|---|---|---|
| 1 | [Fast IO](fast_io.hpp) | 非交互题在入口创建一次 `cp::FastIO io;`，用 `io.in.read(x)`、`io.out.write_int(x, '\n')`。算法头文件不接管标准流。同一输入流只用一种读取器。 |
| 2 | [SCC 和 TwoSat](Graph/scc.hpp) | 记录原始边，求解时自动转为扁平邻接表。在已知规模时可先用 `reserve_edges(m)` 或 `reserve_clauses(m)`。 |
| 3 | [HLD](Graph/hld.hpp) · [LCA](Graph/lca.hpp) · [虚树](Graph/virtual_tree.hpp) | `add_edge` 后第一次 `build(root)` 自动转 CSR，保留邻边插入顺序。加完 n−1 条树边再构建，换根时复用原图。 |
| 4 | [LowLink](Graph/low_link.hpp) | 割点临时标记按位存储，保留原有输出顺序和重边语义。 |
| 5 | [最短路](Graph/shortest_paths.hpp) · [点分治](Graph/centroid_decomposition.hpp) | 知道各行度数可以先传 `reserve_degrees(degree)`，树模板会预留 n−1 条边。 |
| 6 | [整数排序](Offline/integer_sort.hpp) | `cp::integer_order(a, reverse, radix)` 返回稳定下标，`cp::integer_sort(a)` 原地排序。默认至少 1024 项时用基数排序，已排好序则直接返回，跳过无变化的位段。 |
| 7 | [普通莫队](Offline/mo.hpp) · [带修莫队](Offline/mo_with_updates.hpp) · [树上莫队](Offline/tree_mo.hpp) | 共用稳定下标排序。需要比较排序时将 `radix` 参数或 `MoUpdateOptions::radix` 设为 `false`。树上莫队也能传入 CSR。 |
| 8 | [Kruskal](Graph/kruskal.hpp) · [重构树](Graph/kruskal_reconstruction_tree.hpp) | 大批整数边权自动启用基数排序。需要原比较路径时传 `kruskal(n, edges, false)` 或重构树构造的末参 `false`。普通 MST 的同权选边可能不同，重构树保持稳定。 |
| 9 | [离散化](Offline/integer_sort.hpp) · [CDQ](Offline/cdq.hpp) · [区间不同数](Offline/offline_distinct.hpp) | `auto [rank, keys] = cp::compress_integers(a);` 返回零基排名和去重升序键。适用的整数离线查询自动选择整数排序，其他类型保留比较逻辑。 |
| 10 | [CDQ](Offline/cdq.hpp) · [最大流](Graph/max_flow.hpp) | 归并后及 Edmonds–Karp 多轮 BFS 之间，按实际访问量选择局部清零或连续填充。 |
| 11 | [批量读写](fast_io.hpp) | `io.in.read_array(v, n)` 复用向量容量，提前结束返回 `false` 并保留已读前缀。`io.out.write_array(v)` 输出一整行。 |
| 12 | [连续边池](Graph/edge_pool.hpp) | `cp::EdgePool<> g(n, m);` 可在线加弧。`g.for_each(u, visit)` 按逆插入顺序访问，回调接收顶点和权值。非负权可配合 `cp::ShortestPaths::dijkstra_pool(g, s)`。 |
| 13 | [边池整数宽度](Graph/edge_pool.hpp) | `cp::EdgePool<int, std::uint16_t>` 分别指定权值和顶点类型，最多 65536 个顶点。越界抛异常，弧编号仍为 `int`。 |
| 14 | [时间戳数组](Data%20Structures/epoch_array.hpp) · [排序工作区](Offline/integer_sort.hpp) | `cp::EpochArray<long long> x(n);` 支持 `add`、`get`、`set`、`clear`，时间戳回绕时重置。可传 `cp::IntegerSortWorkspace<int> ws;` 给 `cp::integer_order(a, false, true, &ws)`，最后用 `ws.release()` 释放。 |
| 15 | [HLD](Graph/hld.hpp) · [LCA](Graph/lca.hpp) · [虚树](Graph/virtual_tree.hpp) | 构建后可调用 `release_adjacency()` 永久释放原图。保留查询和虚树构造，不能再加边或换根重建。 |

## 树上莫队与重链剖分

[树上莫队](Offline/tree_mo.hpp) 可独立使用 `cp::tree_mo(adj, queries, add, remove, answer)`。点对从 0 开始，路径包含两端和 LCA。回调维护与顺序无关的统计量，初始为空，正常返回后恢复为空。答案按输入顺序返回。需要查询参数时用 `answer(int i)` 读取原始询问编号。两种签名都可调用时优先用 `answer()`。

已有 [HLD](Graph/hld.hpp) 时可用 `cp::tree_mo_hld`，沿重链连续移动。只建一次树且不再访问邻接表时可选剥叶模式。需要反复建树时用 `cp::HLD tree(n)`。下面的调用需要同时引入两份头文件。

```cpp
cp::HLD tree(n, cp::TreeBuild::peel);
for (auto [u, v] : edges) tree.add_edge(u, v);
tree.build(0);
auto result = cp::tree_mo_hld(tree, queries, add, remove, answer, 0, true, &labels);
```

- 上例使用自动块宽、基数排序和 `std::vector<int>` 点权。省略 `&labels` 时增删回调接收顶点编号。
- 最后一个可选参数 `light_first` 默认为 `true`。改为 `false` 只改变询问排序，重链的存储位置不变。实际收益取决于树形和询问分布。

## 专项优化与开关

本表对应 [18 组双语模板](#双语新增模板)，省略 `cp::`。无需开启选项就能沿用普通调用。另见 [PyPy3 版用法](../Templates/README.md#专项优化与开关)。

| No. | Template | Default | Options |
|---|---|---|---|
| 1 | 动态连通性 | 无跨查询删除时按激活时间分桶，用带路径压缩的并查集扫描一次。回滚模式将未关闭区间延伸到补齐后的时间轴末端。 | 查询答案仍按原顺序返回。 |
| 2 | Segment Tree Beats | 对部分命中的同值节点直接计算区间和或最值。 | 整数和、极值和加法标记须能放入 `long long`。 |
| 3 | 换根 DP | 用 CSR 连续存储双向边，复用写入游标数组。 | 边编号和邻接顺序不变，无需另外引入 CSR 头文件。 |
| 4 | Kruskal 重构树 | 默认保留完整倍增表。 | `KruskalReconstructionTree t(n,edges,false,true)` 的第 3 个参数控制降序，第 4 个控制压缩。压缩后叶子只存直接父节点，适合内存紧张的题目。浅树查询可能变慢。 |
| 5 | 整体二分 | 查询数不超过步数的 1/8 时仅重置非空桶，密集时连续清除使用过的前缀。 | 回调顺序不变。 |
| 6 | 函数图 | 入环后只取模一次，尾链跳跃仅访问置位。 | `g.prepare_distances()` 用 O(n) 时间建立反向树 DFS 序，保留两组长度 n 的 int 后可 O(1) 查询距离。传 `false` 释放索引。 |
| 7 | DSU on Tree | 默认逐点删除。 | `dsu_on_tree(adj,add,remove,answer,root,clear)` 在整袋退出时调用无参 `clear()`。仅适合能一次性清空全部统计量的回调。 |
| 8 | 带修莫队 | 块长 0 时自动估计。n ≥ 1024、查询数至少为 ⌊n/2⌋ 且修改数至多为查询数的 1/16 时考虑缩小块长。 | 可传正整数覆盖。原块长约为 n 的 2/3 次幂。 |
| 9 | 分治 DP | `divide_conquer_dp` 仍返回新向量。 | 多层时可用 `divide_conquer_dp_into(prev,cost,next,first,&splits)` 复用容量。输入、输出和决策点向量须互不相同。省略最后一项可跳过决策点存储。 |
| 10 | 稀疏二维树状数组 | 仍可直接 `add(x,y,delta)`。 | 用 `ft.prepare_updates(points)` 为已登记的 k 个坐标缓存更新路径。按传入位置从 0 编号，允许重复。再调 `ft.add_by_id(i,delta)`。耗时 O(k log² n)，额外空间 O(k log n)。`ft.release_updates()` 释放路径并保留树中数值。 |
| 11 | 回文树 | 用 `try_emplace` 合并查找和插入。 | 构造时传 `PalindromicTree t(text,expected)` 或调用 `t.reserve(expected)`，按预计不同回文数预留节点和转移表。 |
| 12 | 圆方树 | 原图使用 CSR，预留块节点容量并在第二次 DFS 前释放建图工作区。 | 对外保留 `adj`。 |
| 13 | Dial | 边权上限 ≤ 63 时用 64 位掩码跳过空桶。更大上限保留循环桶。 | 0/1 权可用 `zero_one_bfs`。 |
| 14 | 矩形并 | 同一矩形的两个事件共用压缩后的 y 下标，每个矩形只做两次二分。 | 仍返回两个无符号 128 位数。 |
| 15 | 树上莫队 | 欧拉序按需建倍增表，纯链使用区间莫队。 | 传入已构建的 HLD 可省去倍增表，额外空间 O(n+q)。 |
| 16 | SWAG | 倒栈前一次预留所需容量。 | 保留非交换运算顺序。 |
| 17 | Slope Trick | 堆顶替换只下沉一次。64 位及以下整型先用 `__int128` 计算差值，存回 T 前检查范围。 | 超出 T 的存储范围会抛出 `std::overflow_error`。需要更大范围可用 `SlopeTrick<__int128>`，中间运算须在该类型范围内。 |
| 18 | 平面最近点对 | 分治子段不超过 8 个点时直接枚举。 | 同距时允许返回任一最优点对。 |

### 多层分治示例

假定已给出满足决策单调性的 `cost(l,r)` 和一层合法的 `prev`。每次交换向量时保留容量。

```cpp
std::vector<long long> next;
std::vector<int> splits;
for (int g = 2; g <= groups; ++g) {
    cp::divide_conquer_dp_into(prev, cost, next, g, &splits);
    prev.swap(next);
}
```

## 三批升级与可选扩展

下表按本次的 C++ 编号排列。1～13 沿用常用调用方式，14～18 均须显式启用。另见 [PyPy3 版 21 项](../Templates/README.md#三批升级与可选扩展)。

| No. | Template | Usage |
|---|---|---|
| 1 | [SegmentTree](Data%20Structures/segment_tree.hpp) | 区间操作跳过重合的祖先，首次挂标记直接保存，后续才合成。 |
| 2 | [ShortestPaths](Graph/shortest_paths.hpp) | 按顶点数和最大非负权上界选择 64 位打包键、普通二元组或 128 位宽路径。用 `result.reachable(v)` 区分不可达与恰好为 `LLONG_MAX` 的有限距离。 |
| 3 | [SuffixIndex](String/suffix_array.hpp) | 稠密整数（包括负数）按最小值平移后直接调用 SA-IS，稀疏值仍先离散化。构建 LCP 时复用逆排名。 |
| 4 | [OrderedMultiset](Data%20Structures/ordered_multiset.hpp) | `insert_unique(x)`、`erase(x)` 避免预查。保留 `bisect_right` 和 `bisect_right_fast`。 |
| 5 | [WaveletMatrix](Data%20Structures/wavelet_matrix.hpp) | 无权模式直接划分压缩键，带权模式继续保留相同键的原始次序。 |
| 6 | [MinCostFlow](Graph/min_cost_flow.hpp) | 增广时只重置上轮发现过的距离，包含提前结束时尚未出堆的点。 |
| 7 | [GomoryHu](Graph/max_flow.hpp) | 建割树复用最后一次失败 BFS 的可达集合。达到容量上限时另行检查残量图。 |
| 8 | [位运算卷积](DP/sos_dp.hpp) | `bitwise_convolution(a,a)` 用同一个向量即可复用正变换。传入两个右值可复用其存储。按位与模式仍传第 3 个参数 `true`。若保存函数指针，需选定常量引用或右值引用重载。 |
| 9 | [offline_distinct](Offline/offline_distinct.hpp) | 仅处理最大查询右端点 R 以内的前缀。整数键均在 0 到 R 时直接寻址，其余按键排序。 |
| 10 | [CentroidDecomposition](Graph/centroid_decomposition.hpp) | `clear()` 只重置受标记影响的重心，不用重新分解。 |
| 11 | [ACAutomaton](String/aho_corasick.hpp) | `ac.for_each_occurrence(text,visit)` 依次调用 `visit(id,start)`，给出从 0 开始的起点。Python 迭代器给出末字符位置。 |
| 12 | [平面几何](Geometry/geometry.hpp) | `Line` 保存单位方向，直线判定采用距离尺度。比较点到线段的距离可用 `seg.dis_point_squared(p)` 省去开方。 |
| 13 | [线性递推](Math/linear_recurrence.hpp) · [NTT](Math/ntt.hpp) | 第 4 个参数可用 `cp::shared_ntt(f)`，如 `cp::linear_recurrence(initial,coeff,k,cp::shared_ntt(f))`。大规模时共享频谱，要求对象 f 在调用期间有效且模数一致。原卷积回调仍可传入。 |
| 14 | [可选 · CSR 最短路](Graph/shortest_paths.hpp) | 同时引入 [CSR](Graph/csr.hpp)，用 `cp::ShortestPaths::dijkstra_csr(csr,s)` 直接读静态邻接。权值非负，无权边按 1 处理。 |
| 15 | [可选 · 分块矩阵](Math/matrix.hpp) | `A.multiply_blocked(B,32)`、`A.power_blocked(k,32)` 支持指定正块长。精确模式须确保中间计算能放入元素类型。 |
| 16 | [可选 · 数位前缀表](DP/digit_dp.hpp) | `dp.prepare_suffix(D,true)` 为每个状态和剩余长度额外存 10 个计数，每位只累加一次。`dp.prepare_suffix(D)` 释放额外表，`dp.prepare_suffix(0)` 全部释放。精确模式须保证所有缓存计数都能放入 `Count`。模计数可用 `DigitDP<Mod,int>` 节省表空间，`Count` 只需能表示 0 到 Mod−1。 |
| 17 | [可选 · 静态前缀频次树](Data%20Structures/persistent_segment_tree.hpp) | `cp::PersistentFrequencyTree<Key> f(a)` 每层每项存两个 int。`kth(l,r,k)` 返回压缩排名，`kth_value(l,r,k)` 返回原值。`range_sum(v,l,r)` 统计前 v 项中排名落入 [l,r) 的数量。版本分叉与更新仍用 `PersistentSegmentTree`。 |
| 18 | [可选 · 在线匹配计数](String/aho_corasick.hpp) | `cp::ACOccurrenceCounter c(patterns)` 接收固定的非空小写字符串集合。逐字符 `c.extend(ch)`，`c.occurrences(i)` 按输入下标查重叠次数。两者均 O(log S)，S 为状态数。`c.reset()` 清空扫描记录。 |

## 双语新增模板

以下 18 个头文件均可单独使用。两种语言的回调、返回值与区间约定见 [双语用法表](../Templates/README.md#双语新增模板)。

| No. | C++ | Python | Usage |
|---|---|---|---|
| 1 | [dynamic_connectivity.hpp](Offline/dynamic_connectivity.hpp) | [Dynamic Connectivity.py](../Templates/Offline/Dynamic%20Connectivity.py) | `DynamicConnectivity(n)`，可重复加边，`solve()` 返回查询答案。 |
| 2 | [segment_tree_beats.hpp](Data%20Structures/segment_tree_beats.hpp) | [Segment Tree Beats.py](../Templates/Data%20Structures/Segment%20Tree%20Beats.py) | `SegmentTreeBeats(a)`，要求和、极值和待下传的加法标记都能放入 `long long`。 |
| 3 | [rerooting_dp.hpp](Graph/rerooting_dp.hpp) | [Rerooting DP.py](../Templates/Graph/Rerooting%20DP.py) | `rerooting_dp` 接收无向边对，按输入顺序合并。用边编号查权重。 |
| 4 | [kruskal_reconstruction_tree.hpp](Graph/kruskal_reconstruction_tree.hpp) | [Kruskal Reconstruction Tree.py](../Templates/Graph/Kruskal%20Reconstruction%20Tree.py) | `KruskalReconstructionTree(n,edges)`，`bottleneck` 返回 `optional<long long>`。 |
| 5 | [parallel_binary_search.hpp](Offline/parallel_binary_search.hpp) | [Parallel Binary Search.py](../Templates/Offline/Parallel%20Binary%20Search.py) | `parallel_binary_search` 支持空前缀，依次传 `reset`、`apply`、`check`。 |
| 6 | [functional_graph.hpp](Graph/functional_graph.hpp) | [Functional Graph.py](../Templates/Graph/Functional%20Graph.py) | `FunctionalGraph(nxt)`，`jump(u,k)` 进入环后按环长取模。 |
| 7 | [dsu_on_tree.hpp](Graph/dsu_on_tree.hpp) | [DSU on Tree.py](../Templates/Graph/DSU%20on%20Tree.py) | `dsu_on_tree` 接收树的邻接表，返回按顶点编号排列的子树答案。 |
| 8 | [mo_with_updates.hpp](Offline/mo_with_updates.hpp) | [Mo with Updates.py](../Templates/Offline/Mo%20with%20Updates.py) | `mo_with_updates` 使用 `MoOperation<T>::set(i,x)` 和 `query(l,r)`。 |
| 9 | [divide_conquer_dp.hpp](DP/divide_conquer_dp.hpp) | [Divide and Conquer DP.py](../Templates/DP/Divide%20and%20Conquer%20DP.py) | `divide_conquer_dp(prev,cost,first,&splits)` 可记录分割点。只读 `first..n` 的答案。 |
| 10 | [sparse_fenwick_2d.hpp](Data%20Structures/sparse_fenwick_2d.hpp) | [Sparse Fenwick 2D.py](../Templates/Data%20Structures/Sparse%20Fenwick%202D.py) | `SparseFenwick2D<Coord,Sum>`，查询边界不用预先登记，矩形和须能放入 `Sum`。 |
| 11 | [palindromic_tree.hpp](String/palindromic_tree.hpp) | [Palindromic Tree.py](../Templates/String/Palindromic%20Tree.py) | `PalindromicTree(text)` 按字节处理，`longest_suffix()` 返回长度。 |
| 12 | [block_cut_tree.hpp](Graph/block_cut_tree.hpp) | [Block Cut Tree.py](../Templates/Graph/Block%20Cut%20Tree.py) | `BlockCutTree(n,edges)` 支持不连通图，`adj` 为圆方森林。 |
| 13 | [small_weight_shortest_paths.hpp](Graph/small_weight_shortest_paths.hpp) | [Small Weight Shortest Paths.py](../Templates/Graph/Small%20Weight%20Shortest%20Paths.py) | `zero_one_bfs`、`dial` 可传单个源点或 `vector<int>`。 |
| 14 | [rectangle_union.hpp](Geometry/rectangle_union.hpp) | [Rectangle Union.py](../Templates/Geometry/Rectangle%20Union.py) | `rectangle_union` 接收 `vector<array<long long,4>>`，面积和周长均为 `unsigned __int128`。 |
| 15 | [tree_mo.hpp](Offline/tree_mo.hpp) | [Tree Mo.py](../Templates/Offline/Tree%20Mo.py) | `tree_mo` 按点对次序返回路径答案，支持 `answer(i)`。已有 HLD 时见[重链用法](#树上莫队与重链剖分)。 |
| 16 | [swag.hpp](Data%20Structures/swag.hpp) | [SWAG.py](../Templates/Data%20Structures/SWAG.py) | `cp::SWAG q(op,identity)` 支持 C++17 类型推导，仿函数应可在 `const` 对象上调用。 |
| 17 | [slope_trick.hpp](DP/slope_trick.hpp) | [Slope Trick.py](../Templates/DP/Slope%20Trick.py) | `SlopeTrick<>` 默认使用 `long long`，平移、堆内断点及函数值均须在类型范围内。 |
| 18 | [closest_pair.hpp](Geometry/closest_pair.hpp) | [Closest Pair.py](../Templates/Geometry/Closest%20Pair.py) | `closest_pair` 返回 `optional<ClosestPair>`，字段为 `distance_squared`、`i`、`j`。最小距离平方须能放入 `unsigned __int128`。 |

## 模卷积与形式幂级数

[ntt.hpp](Math/ntt.hpp) 中的 `cp::NTT<>` 和 `cp::FPS<>` 共用以下接口，系数低次在前。默认模数 998244353。各项与 Python 的对应关系见 [12 项用法](../Templates/README.md#模卷积与形式幂级数)。

- **普通乘法**　`f.convolution(a,b)` 自动选择直接乘法、基 4 NTT 或带高位修正的循环卷积。`f.convolution_into(a,b,out)` 可让输出与任意输入使用同一个向量。逆变换仅对有效输出做归一化。
- **固定因子**　按需用 `auto kernel = f.prepare_kernel(a,max_length)` 保存 a 的独立频谱和根表。后续 `kernel.convolve(b)` 或 `kernel.convolve_into(b,out)` 要求 b 的长度不超过 max_length。前者在结果很短时会缩减容量，后者保留 `out` 的工作空间。非空时，按上限计算的补齐长度 z 必须支持 NTT。准备和每次查询 O(z log z)，快照 O(z)。构造它的对象销毁后仍可用。
- **缓存**　原有根表按需增长，`f.release_roots()` 释放根表。构造时用 `cp::FPS<> f(std::nullopt,true)` 保留额外工作向量，可用 `f.release_workspace()` 释放。两项释放都不会影响已生成的固定因子。
- **变换顺序**　`f.ntt(a)` 与 `f.ntt(a,true)` 使用自然顺序。低层 `butterfly(a)` 输出位逆序，`butterfly_inv(a)` 不归一化，要恢复原系数可传 `true` 作为第二个参数。
- **形式幂级数**　`inv`、`log`、`exp` 默认对不超过 32 个有效系数的多项式用递推，按模数分批取模。小指数用截断乘法，`exp` 和 `sqrt` 可直接补算尾部。长除法按变换成本自动选择低位截断或循环修正。多点求值递归前释放不再使用的商。
- **平移和等比点求值**　`f.taylor_shift(a,c)` 返回 f(X+c) 的系数，要求 a 长度不超过模数。`f.geometric_eval(a,start,ratio,count)` 按 i = 0 到 count−1 返回 f(start·ratioⁱ)。两者都在 `cp::FPS<>` 中提供。
- **[线性递推与有理函数](Math/linear_recurrence.hpp)**　默认可单独使用。高阶递推可将同模数卷积作为第 4 个参数传入。下面两个表达式都求第 k 个斐波那契数，从 0 编号。

```cpp
cp::NTT<> f;
auto multiply = [&](const auto& a, const auto& b) { return f.convolution(a,b); };
int term = cp::linear_recurrence({0,1}, {1,1}, k, multiply);
int coefficient = cp::bostan_mori({0,1}, {1,-1,-1}, k, multiply);
```

## Linux GCC 优化

第 **3、7、8、10** 项按需启用。下表省略 `cp::`。对应的五项 Python 用法见 [PyPy3 接口](../Templates/README.md#几何与大规模输入)。

| No. | API | Usage |
|---|---|---|
| 1 | [Circle](Geometry/geometry.hpp) | 两圆半径差距大时，从小圆计算弦中点和弦长。相交时第一个点在有向圆心连线左侧。圆相关判定的容差下限为 1e−9。 |
| 2 | [ACAutomaton](String/aho_corasick.hpp) | 普通匹配跳过失败链权值累加。默认接口接收并返回有符号 64 位权值，需要更大范围时使用 `WideACAutomaton`。中间累加超出有符号 128 位或结果超出返回类型会抛出 `std::overflow_error`。 |
| 3 | [MaxFlow(n,true)](Graph/max_flow.hpp) | **可选**。多条增广路共用长前缀时复用遍历。普通稀疏图可保留默认模式。`GomoryHu(n,true)` 也支持。 |
| 4 | [WaveletMatrix](Data%20Structures/wavelet_matrix.hpp) | 带权构造只在原序和末层保留完整前缀和，中间层只存零分支。相同键仍按输入顺序取权值。 |
| 5 | [NTT](Math/ntt.hpp) | 直接乘法分块归一化长数组。自动选择时考虑补齐长度、自乘和工作区，仍可手动指定短边阈值。 |
| 6 | [WeightedUnionFind](Data%20Structures/weighted_union_find.hpp) | 直接连到根的节点跳过路径压缩。模差用一次减法和必要的加法归一化。精确模式的存储值与答案仍需在 `long long` 范围内。 |
| 7 | [VirtualTree(n,true)](Graph/virtual_tree.hpp) | **可选**。分块 RMQ 的预处理时间和空间均为 O(n)，LCA 仍为 O(1)。查询常数可能高于默认稀疏表。 |
| 8 | [trie.reserve_keys(k)](Data%20Structures/binary_trie.hpp) | **可选**。k 为所有组同时存在的不同键总数上限。`BinaryTrie<64>::node_bound(k)` 估算含根的节点上界。构造参数仍表示节点数。若前缀高度重合，按上界预留可能浪费空间。 |
| 9 | [FPS::interpolate](Math/ntt.hpp) | 每 32 点组成一个叶块，批量求逆时复用根缓冲区，合并后释放子树。点在模意义下必须互异。 |
| 10 | [subset_convolution&lt;Mod&gt;(a,b,true)](DP/sos_dp.hpp) | **可选**。N=2^b 时，每张正变换表从 (b+1)N 缩至 N+bN/2 项。时间仍为 O(b²N)。精确模式用 `subset_convolution(a,b,true)`。 |
| 11 | [Fast IO](fast_io.hpp) 与数值转换 | 写整数时为符号和分隔符预留空间。组合数、矩阵、模整数、字符串哈希在确认值域后显式转换。 |

## Python 优化对照

下表沿用 [Linux PyPy3 的 16 项编号](../Templates/README.md#linux-pypy3-优化)，省略 `cp::`。第 14、16 项的末尾开关默认为 `false`。

| No. | API | Usage |
|---|---|---|
| 7 | [KMP](String/kmp.hpp) | `KMP(pattern).search(text)` 单趟返回 0 基匹配位置。长于文本的模式直接返回空结果，空模式一次生成 n+1 个位置。 |
| 8 | [PersistentSegmentTree](Data%20Structures/persistent_segment_tree.hpp) | `from_prefixes(a)` 预留所有前缀路径。已排序输入按顺序分配离散化编号，乱序输入在去重后按固定轮数查找。 |
| 10 | [PositionXorBasis](Data%20Structures/xor_basis.hpp) | `PositionXorBasis<Bits>::range_can_make(a,queries)` 只处理到最大右端点。满秩后缓存主元位置的最小值，覆盖全部主元的查询可跳过消元。输入值须能用 Bits 位无符号数表示。 |
| 12 | [hungarian](Graph/bipartite_matching.hpp) | `hungarian(cost,maximize)` 记录各列被访问时的松弛量，每轮只更新访问过的行列，内部用 128 位整数。 |
| 13 | [LowLink](Graph/low_link.hpp) | `build()` 复用入边编号标记桥，以顶点为单位存储边双分量遍历所需的信息，保留重边语义。 |
| 14 | [DifferenceConstraints](Graph/shortest_paths.hpp) · [MinCostFlow](Graph/min_cost_flow.hpp) | **可选**。`DifferenceConstraints(n,upper,true)` 与 `MinCostFlow(n,maximize,true)` 在解约束或初始化势时尝试拓扑松弛，遇环回退。第二个参数分别是初始上界和是否最大化。单源可调用 `graph.dag_or_spfa(s)`。 |
| 15 | [Trie](String/trie.hpp) | `insert(word)` 在链接新节点前验证待建后缀并一次扩容。非法字符或节点超限不会留下部分前缀。 |
| 16 | [Mo](Offline/mo.hpp) | **可选**。`mo_frequency_sums(a,queries,f,true)` 和 `mo_frequency_sums_radix(a,queries,f,true)` 用 O(n) 额外空间缓存纯函数的贡献，要求 `f(x,0)==0`。常用整数类型用加宽的有符号差值，其他类型缓存相邻频次的原值。 |

## 可选扩展

第 15～18 项均需显式调用。原来的通用接口仍可使用。

| No. | API | Usage |
|---|---|---|
| 15 | [mo_frequency_sums_radix(a,queries,f)](Offline/mo.hpp) | 适合大量 32 位及以下整数。两趟基数排序分配计数下标，回调仍收到原值。压缩耗时 O(n+65536)，桶占约 256 KiB。一般类型用 `mo_frequency_sums`。 |
| 16 | [`OrderedMultiset<T>::from_sorted(a)`](Data%20Structures/ordered_multiset.hpp) | 非降序向量可含重复值。一次合并相邻相同键，O(n) 建树。乱序输入用原构造函数。 |
| 17 | [tree.prod_direct(l,r,backward)](Data%20Structures/implicit_treap.hpp) | 直接聚合半开区间，无需拆分、合并。默认正序，传 `true` 逆序。数值求和沿用前缀差。 |
| 18 | [tree.bisect_right_fast(x)](Data%20Structures/ordered_multiset.hpp) | 单次向下遍历，统计不大于 x 的元素数，包含重复值。和 `bisect_right(x)` 返回值相同。 |

## 数据结构

| C++17 | Python source | Usage |
|---|---|---|
| [FenwickTree](Data%20Structures/fenwick_tree.hpp) | `Fenwick Tree.py`、`ACL/BIT.py` | 用数组 O(n) 建树。`add(i,d)` 单点加，`sum(l,r)` 求和。前缀二分要求各项非负。 |
| [RangeFenwickTree](Data%20Structures/fenwick_tree.hpp) | `Fenwick Tree.py` | 区间加求和用 `RangeFenwickTree<T> bit(n)` 或传向量线性建树。更新 `range_add(l,r,d)`，查询 `range_sum(l,r)`、`prefix_sum(r)`，均为 O(log n)。T 须容纳差分、下标乘积和中间和，必要时用 `__int128`。 |
| [SegmentTree](Data%20Structures/segment_tree.hpp) | `ACL/SegTree.py`、`ACL/LazySeg.py` | 普通构造 `cp::SegmentTree t(a,e,op)`。`compact_segment_tree(a,e,op)` 只存 2n 个聚合值。两者都可再传 `id,mapping,compose`，紧凑版用 n 个标记槽。支持 `find_first`、`find_last`。 |
| [SparseTable](Data%20Structures/sparse_table.hpp) | `SpraseTree.py` | 静态幂等运算用 `SparseTable(a,op)`。仅查最值可用 `BlockRMQ(a)`，最大值传 `std::greater<int>{}` 等严格比较器。O(n) 时间及空间建表，`query` 和 `arg_query` 为 O(1)，并列取最左下标。 |
| [DisjointSparseTable](Data%20Structures/disjoint_sparse_table.hpp) | `Disjoint Sparse Table.py` | `cp::DisjointSparseTable t(a,op,e)`。静态半开区间 `prod(l,r)` 最多合并一次，空区间返回 e。要求结合律，保留非交换运算的顺序。可传普通 lambda，自定义仿函数用 `operator() const`。建表需要 O(n log n) 个存储值。 |
| [PrefixSum2D](Data%20Structures/prefix_sum_2d.hpp) | `2DPresum.py` | `sum(r1,c1,r2,c2)` 查询行、列均左闭右开的矩形。 |
| [UnionFind](Data%20Structures/union_find.hpp) | `UnionFind.py`、`Graph.py`、`ACL/DSU.py` | `unite(x,y)` 仅合并成功时返回真。`same`、`size` 查连通性和大小，`groups()` 列出各组。 |
| [WeightedUnionFind](Data%20Structures/weighted_union_find.hpp) | `Weighted UnionFind.py` | `unite(x,y,w)` 约束 `value[y]-value[x]=w`，矛盾时返回假。构造时可传正模数。 |
| [RollbackUnionFind](Data%20Structures/rollback_union_find.hpp) | `Rollback UnionFind.py` | 修改前保存 `snapshot()`，用 `rollback(token)` 撤回当前分支的合并。 |
| [PersistentSegmentTree](Data%20Structures/persistent_segment_tree.hpp) | `Persistent Segment Tree.py` | 全零树的版本号为 0，`add`、`set` 返回新版本。用 `from_prefixes(a)` 迭代构建前缀版本后可查 `kth_value(l,r,k)`。 |
| [WaveletMatrix](Data%20Structures/wavelet_matrix.hpp) | `Wavelet Tree.py` | 静态序列查 `quantile(l,r,k)`、频次与前驱后继。需要区间权值和时构造函数再传权重数组。 |
| [OrderedMultiset](Data%20Structures/ordered_multiset.hpp) | `SortedList.py`、`ScapeGoatTree.py` | 可重复插入、按排名取值，也可用 `insert_unique` 去重。`OrderedMultiset<long long,5>` 的 `rank_sum(i)` 统计排名模 5 为 i 的和。 |
| [VEBTree](Data%20Structures/veb_tree.hpp) | `VEBTree.py` | 构造时给出无符号键的位宽 1 至 64。稀疏存储，`predecessor` 和 `successor` 查严格前驱后继。 |
| [ImplicitTreap](Data%20Structures/implicit_treap.hpp) | `Implicit Treap.py` | 默认维护序列和及区间加。`make_implicit_treap(a,e,op)` 支持双向聚合。带标记时用 `make_implicit_treap<Tag>(a,e,op,map,compose)`，再调 `apply(l,r,f)`、`prod(l,r)`、`reverse_prod(l,r)`。 |
| [BinaryTrie](Data%20Structures/binary_trie.hpp) | `0-1 Trie.py`、`0-1 array version.py`、`String.py` | `BinaryTrie<Bits,Groups>` 默认 32 位、1 组。`xor_all(mask)` 在 O(1) 内影响所有组的已有键。`kth_xor(x,k,g)` 和 `kth_key(x,k,g)` 分别返回异或结果与当前键。最值和阈值查询也可指定组。 |
| [XorBasis](Data%20Structures/xor_basis.hpp) | `Linear Base.py` | `XorBasis` 保留原输入下标及见证。`PositionXorBasis<B>` 支持位置限制，`range_can_make(a,queries)` 批量判断 `(l,r,x)`。树上用两端根路径的基调用 `a.path(b,lca_depth)`，合并 O(B²)。 |
| [DynamicBitset](Data%20Structures/dynamic_bitset.hpp) | `Bitset.py` | 按 64 位字存储。子集和先 `b.set(0)`，对各非负权重调用 `b.shift_or(w)`，原地并入左移结果。另有 `shift_or_right(w)` 并入右移结果、`shift_and(w)` 与左移结果求交。均保持位宽，额外空间 O(1)。 |
| [bit_operations](Data%20Structures/bit_operations.hpp) | `Popcount.py` | `popcount`、`count_trailing_zeros`、`for_each_submask`。输入 0 的末尾零数为 64。 |
| [ConvexHullTrick](Data%20Structures/convex_hull_trick.hpp) | `Convex Hull Trick.py` | 查询 x 不降。求最小值时插入斜率不升，构造传 `true` 求最大值时斜率不降。均摊 O(1)。 |
| [LiChaoTree](Data%20Structures/li_chao_tree.hpp) | `Li Chao Tree.py` | 用所有可能的查询横坐标构造。允许任意顺序 `add_line(m,b)` 和 `query(x)`。 |

## 图论

| C++17 | Python source | Usage |
|---|---|---|
| [CSR](Graph/csr.hpp) | `CSR.py` | 静态图用 `CSR(n,edges,undirected)` 或 `CSR::weighted(n,triples,undirected)`。`g[u]` 是零复制邻接视图，`edge_range` 返回在 `to` 与 `weights` 中的下标区间。可直接接拓扑排序和树后序。 |
| [ShortestPaths](Graph/shortest_paths.hpp) | `Graph.py`、`Difference Constraint.py` | `add_edge` 默认有向，非负权用 `dijkstra`，堆键宽度按图的权值上界选择，`spfa` 可判可达负环。同文件提供 `DifferenceConstraints` 和 `shortest_cycle`。 |
| [topological_sort](Graph/topological_sort.hpp) | `Graph.py` | 传邻接表，有环返回 `nullopt`。`tree_postorder` 同时返回后序和父节点。 |
| [kruskal](Graph/kruskal.hpp) | `Kruskal.py` | `kruskal(n,edges)` 返回最小生成树与总权，不连通返回 `nullopt`。 |
| [BipartiteMatching](Graph/bipartite_matching.hpp) | `Hungrian.py` | `BipartiteMatching` 求无权最大匹配和最小点覆盖。稠密带权指派用 `hungarian(cost,maximize)`，返回总权与每行的列号。矩形矩阵匹配较小一侧，未匹配行填 -1，总权须在有符号 64 位内。 |
| [SCC · TwoSat](Graph/scc.hpp) | `Tarjan.py`、`Tarjan_SCC.py`、`ACL/SCC.py`、`ACL/2SAT.py` | 迭代 Tarjan。`ids()` 默认按拓扑序分配分量编号。布尔约束用 `TwoSat::add_clause` 和 `solve()`。 |
| [LowLink](Graph/low_link.hpp) | `Tarjan.py`、`Tarjan_Bridge.py`、`Tarjan_Cut.py` | 无向图可含重边。`build()` 计算割点、桥、点双和边双，仅查割点与桥用 `build(false)`。 |
| [LCA](Graph/lca.hpp) | `Graph.py` | 加边后 `build(root)`，按实际最大深度 D 建表，耗时和空间为 O(n log(D+2))。支持 `lca`、`ancestor`、`distance` 和 `path`。 |
| [HLD](Graph/hld.hpp) | `HLD.py`、`TreeDecompose.py` | 以 `pos[u]` 放点权。`apply_path(u,v,visit,edges)` 按路径方向回调 `visit(l,r,reversed)`，无需分配区间列表。`kth_on_path(u,v,k)` 从 u 起算。`rooted_parent`、`rooted_size`、`rooted_lca` 首参为临时根。 |
| [VirtualTree](Graph/virtual_tree.hpp) | `Auxiliary Tree.py` | 原树 `build()` 一次，再按批调用 `build_virtual_tree(keys)`。返回根，空集返回 -1。 |
| [CentroidDecomposition](Graph/centroid_decomposition.hpp) | `Centroid Decomposition.py` | 要求非负边权。`build()` 后用 `mark(u)` 标记，`query(v)` 查到最近标记的距离，`clear()` 清空标记。 |
| [MaxFlow](Graph/max_flow.hpp) | `Dinic.py`、`Dinic_Optimized.py`、`Edmond_Karp.py`、`MaxFlow.py`、`ACL/MF.py` | `flow`、`flow_scaling`、`edmonds_karp` 重复调用返回新增流量。`add_edge_with_bound` 加上下界，`reset_flow()` 保留容量并重置流。无向图用 `GomoryHu(n)`，每条边只加一次，`build()` 跑 n−1 次最大流，`query(u,v)` 对不同顶点耗时 O(log n)。 |
| [MinCostFlow](Graph/min_cost_flow.hpp) | `Ford-Fulkerson.py`、`MCMF.py`、`ACL/MCMF.py` | 默认最小费用，`MinCostFlow(n,true)` 取最大费用。可含负权边，残量图中不能有可改善目标的费用环。优先处理零约化费用边，同价最优解的具体边流量可能变化。 |

## 离线查询与动态规划

| C++17 | Python source | Usage |
|---|---|---|
| [offline_distinct](Offline/offline_distinct.hpp) | `Offline Distinct.py` | `offline_distinct(a,queries)` 按原顺序返回每段的不同值个数。用上次出现位置和树状数组处理。 |
| [mo_queries](Offline/mo.hpp) | `Mo.py` | 回调接收下标，支持左右端分开维护。普通莫队默认对至少 1024 条查询用基数排序，每趟只搬运下标。32 位键的排序空间约为 12q 字节加 8 KiB，64 位键约为 16q 字节加 8 KiB。传 `mo_queries(n,queries,add,remove,answer,0,false)` 可指定比较排序。相同排序键保留原始编号顺序，答案按输入顺序返回。按频次求贡献可用 `mo_frequency_sums(a,queries,f)`，要求 `f(x,0)=0`。 |
| [dominance_counts_3d](Offline/cdq.hpp) | `CDQ.py` | 输入三维点数组。统计三个坐标分别不大于当前点的点数，默认排除自身，计入其他重复点。 |
| [DigitDP](DP/digit_dp.hpp) | `Digit DP.py` | `DigitDP<Mod>(states,initial,step,accept)` 预计算转移，拒绝时返回 -1。`count_range(low,high)` 接受十进制字符串，0 消耗一个真实数字。相同规则下多次查询可先 `dp.prepare_suffix(D)`，用 O(10SD) 时间、O(SD) 空间预处理，D 位以内每次 O(10D)。更长的界限使用滚动数组，传 0 释放缓存。精确模式下所有状态的后缀计数也要能放进 Count。 |
| [sos_transform](DP/sos_dp.hpp) | `SOS DP.py` | `sos_transform` 原地子集或超集变换。`bitwise_convolution` 做 OR 或 AND，`subset_convolution` 做不相交子集卷积。自乘时两次传同一向量以共享变换表，模运算还会合并对称乘积。`fwht(a,inverse)` 和 `xor_convolution(a,b)` 支持精确整数或奇模数，长度为正的 2 的幂。 |

## 数学

| C++17 | Python source | Usage |
|---|---|---|
| [ModInt](Math/modint.hpp) | `ModInt.py` | `using Mint = cp::ModInt<998244353>`。支持整数混算、`pow`、`inv`，`val()` 取非负代表元。可用合数模数，除数必须可逆。 |
| [Factorials · CompositeBinomial](Math/combinatorics.hpp) | `Factorial.py`、`Lucas Theorem.py` | `Factorials<p> f` 要求 p 为素数。`f.ensure(n)` 或查询时自动扩表，n 必须小于 p。`lucas` 按需扩到所用的最大数位，适合小素数。`CompositeBinomial(m)` 要求各素数幂可建表。 |
| [Sieve](Math/sieve.hpp) | `Prime.py`、`Mobius.py` | 只列素数用 `prime_list(n)`，结果以外约需 n/16 字节。`Sieve(n)` 在线性时间生成素数、最小素因子、φ 和 μ 表，查询限表内正整数。`divisor_transform` 支持原地逆变换。 |
| [crt · floor_sum](Math/modular_arithmetic.hpp) | `Excrt.py`、`Factorial.py`、`Floor Sum.py`、`ACL/Math.py` | `crt(residues,moduli,weights)` 的权重可省略，无解返回 `(0,0)`，周期须能存入 `long long`。`floor_sum(n,m,a,b)` 沿用 ACL 参数顺序。 |
| [cipolla](Math/quadratic_residue.hpp) | `QuadraticResidue.py` | `cipolla(a,p)` 要求 p 为素数，返回两个模平方根或 `nullopt`。 |
| [NTT](Math/ntt.hpp) | `FFT.py`、`ACL/FFT.py`、`ACL/FPS.py` | `NTT<>` 和 `FPS<>` 默认模数 998244353，系数从低到高。`convolution(a,b)` 返回乘积，`convolution_into(a,b,out)` 可复用输出。`FPS<>` 还支持形式幂级数、带余除法及多点求值和插值。 |
| [linear_recurrence · bostan_mori](Math/linear_recurrence.hpp) | `Linear Recurrence.py` | `linear_recurrence(initial,coeff,k)` 的系数按最近项在前排列。`bostan_mori(P,Q,k)` 取 P/Q 的第 k 次系数，要求 Q 的常数项可逆。下标从 0 开始，默认模数 998244353。 |
| [Matrix](Math/matrix.hpp) | `Matrix.py` | `Matrix<int,Mod>` 用于模运算。`inverse_mod`、`determinant_mod` 要求素数模数，一般模数用 `determinant_general_mod`。32 位模乘按模数分批累加，右矩阵含未归一化数值时可能另存一份副本。实数消元 `gauss_float` 和 `determinant_float` 默认按列缩放容差，传非负 `eps` 可指定绝对容差。病态矩阵仍有数值误差。 |

## 字符串

| C++17 | Python source | Usage |
|---|---|---|
| [KMP](String/kmp.hpp) | `KMP.py` | `cp::KMP(pattern).search(text)` 返回所有匹配起点，保留重叠匹配。 |
| [z_algorithm](String/z_algorithm.hpp) | `Z_Algorithm.py`、`Suffix Array.py`、`ACL/String.py` | `z_algorithm(s)` 计算各后缀与原串的最长公共前缀长度。匹配用 `find_all_occurrences(text,pattern)`。 |
| [manacher](String/manacher.hpp) | `Manacher.py` | 线性预处理后用 `is_palindrome(radii,l,r)` 常数时间判回文。枚举用 `palindrome_ranges(s,emit)`，逐个传区间。 |
| [Trie](String/trie.hpp) | `String.py` | 仅接受小写 a–z。`insert` 插入，`search` 完整查词，`starts_with` 查前缀。 |
| [ACAutomaton](String/aho_corasick.hpp) | `AC Automation.py` | 小写 a–z。先用 `insert_string(pattern,id,weight)` 注册再 `build()`。`search` 按节点给次数，`find_all_occurrences` 按 ID 给起点。`match_weight(text)` 统计匹配总权，支持 `next`、`link`、`bfs_order` 和 `fail_tree`。 |
| [StringHash](String/string_hash.hpp) | `String.py` | 可指定基数和模数，使用 `get_hash(l,r)`。跨串比较时需统一参数与长度，哈希值可能碰撞。 |
| [suffix_array](String/suffix_array.hpp) | `Suffix Array.py`、`ACL/String.py` | 字节串和有界整数可用 SA-IS。可选 `SuffixIndex(s)` 保存排名和相邻 LCP，按需构建 RMQ。`lcp`、`compare_substring`、`equal_substring` 预处理后 O(1)，`longest_repeated_substring()` 返回最左最长重复区间。 |
| [SuffixAutomaton](String/suffix_automaton.hpp) | `Suffix Automaton.py` | 支持 `extend`、子串计数、`occurrences` 和最长公共子串。修改后首次统计出现次数需要 O(n) 重建。 |

## 几何

| C++17 | Python source | Usage |
|---|---|---|
| [ConvexHull](Geometry/convex_hull.hpp) | `ConvexHull.py` | `HullPoint` 使用整数坐标，绝对值不超过 10¹⁸。支持严格内部、含边界判点和旋转卡壳求直径。 |
| [Point · Line · Circle · Polygon](Geometry/geometry.hpp) | `Geometric.py` | 浮点几何使用 `long double`，角度用弧度，默认绝对容差为 1e−9。 |
| [iou](Geometry/iou.hpp) | `IoU.py` | 两个轴对齐矩形均按 `(x1,y1,x2,y2)` 给出，并集面积为 0 时返回 0。 |

## 读写与哈希

| C++17 | Source | Usage |
|---|---|---|
| [FastInput · FastOutput · chmin · chmax](fast_io.hpp) | `Fast IO.py` | 批量输入用 `read(x)`，到文件末尾返回假，`line(s)` 读取当前行剩余内容。`write_int(x,'\n')` 支持 128 位整数。避免与 `cin`、`scanf` 等混读。`cp::chmin(x,y)` 和 `cp::chmax(x,y)` 要求两项同类型，仅在 y 严格更小或更大时更新 x 并返回 `true`，相等时保留原值。 |
| [Hash.cpp](Hash.cpp) | `Hash.py`、原 `Hash.cpp` | 字节串或整数序列双哈希，`GetHash(l,r)` 不含右端点。`CheckEqual(a,b,k)` 检查闭区间内每个完整 k 长块是否等于前缀。只比较等长序列，结果可能碰撞。 |
| [Unordered_map.cpp](Unordered_map.cpp) | 原 `Unordered_map.cpp` | `custom_hash` 支持整数键和整数对键。双哈希键可写 `std::unordered_map<p64,int,custom_hash>`。 |

## 组合使用与边界条件

- **树剖接线段树**　`h.apply_path(u,v,visit)` 给出的区间可以直接传给 `t.prod(l,r)`。非交换运算需要按 `reversed` 选择正向或反向聚合。边权放在深端，路径调用末尾传 `true`。`is_ancestor(u,v)` 允许相等，`jump(u,k)` 超过根返回 -1。
- **线段树搜索**　`find_first(l,r,match)` 和 `find_last` 只适用于可按“任一子块命中”合并的判断，例如最大值达到阈值。未命中返回 -1。前缀累计条件应选 `max_right` 或 `min_left`。懒标记 `mapping(f,s)` 可再接长度或绝对端点 `l,r`。`compose(newer,older)` 先执行旧标记。
- **泛型 Treap**　`map(f,s,len)` 需对长度为 1 的叶子和整段都有效，且与翻转可交换。运算和映射为 O(1) 时，区间操作期望 O(log n)。拼接实际字符串的复制开销需额外计入。
- **异或查询**　`PositionXorBasis<B>::range_can_make` 用一份基扫描，时间 O((n+q)B)，额外空间 O(n+q+B)。在线查询可保存每个前缀的快照，在右端快照调用 `can_make(x,l)`。异或卷积走整数模式时，逆变换归一化之前的中间结果也要能存下。
- **自动机和后缀索引**　AC 的每次插入都计入权值，重复 ID 必须对应同一模式。建好后第一次调用 `match_weight`、`weighted_sum` 或 `state_weight` 额外耗时 O(节点数)。此后前两者按文本长度线性扫描，后者耗时 O(1)。`is_terminal` 包含后缀匹配。后缀索引可显式 `prepare_rmq()`。大量查询用 `prepare_rmq(true)` 加速块内最小值查询，每个相邻 LCP 额外占 4 字节。`rank(n)` 为 -1，`count_distinct_substrings()` 不计空串。
- **模卷积**　`NTT<>` 和 `FPS<>` 默认综合短边、补齐长度、自乘和缓存情况选择算法。`NTT<> f(std::nullopt,true)` 自动选择并复用工作区。`NTT<> f(48,true)` 将短边直接乘法阈值设为 48 并保留工作区。传 0 可令合法长度都走 NTT。模数必须是奇素数，变换长度为整除模数减一的 2 的幂。不满足长度条件时，小规模乘积最多 2²⁰ 对系数可回退，超过限制且未命中短边规则时抛出异常。`release_workspace()` 释放额外缓冲区。
- **形式幂级数**　`FPS<> f` 的 `trunc(a,n)`、`inv(a,n)`、`log(a,n)`、`exp(a,n)`、`power(a,k,n)`、`sqrt(a,n)` 均返回前 n 项。求逆要求常数项非零，倍增时复用频域结果。形式对数和指数分别要求常数项为 1 和 0，幂指数 k 非负。开方选较小首项根，无解抛出异常。`derivative(a)` 和 `integral(a)` 求导和零常数积分，积分下标必须小于模数。`divmod(a,b)` 要求非零除式。`multipoint(a,xs)` 可重复取点，`interpolate(xs,ys)` 要求各点模意义下互异。内部卷积同样受长度限制。

## 迁移范围

合并依据是算法和用途，函数名和参数顺序以 C++ 函数前的英文注释为准。原目录中的 `Baby Step Giant Step.py`、`Pollard_Rho.py` 和 `ACL/PrimeFactors.py` 未转换。
