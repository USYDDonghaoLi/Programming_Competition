# 竞赛模板速查

Python 模板只用标准库，按整份文件复制，保留顶部导入和辅助函数。下文的 ACL 指仓库中的 [ACL by shakayami](../ACL%20by%20shakayami/)。两个目录的 C++ 版本及原来的 `Hash.cpp`、`Unordered_map.cpp` 见 [C++ 竞赛模板速查](../C%2B%2B%20Template/README.md)。

## 按目录查找

[Data Structures（24）](Data%20Structures/) · [Graph（25）](Graph/) · [Offline（8）](Offline/) · [DP（4）](DP/) · [Math（13）](Math/) · [String（8）](String/) · [Geometry（5）](Geometry/)

[Fast IO.py](Fast%20IO.py) 和 [Hash.py](Hash.py) 保留在根目录。在仓库根目录可用 `from Templates.Graph.Dinic import Dinic` 导入图论模板。遇到目录或文件名含空格时，先执行 `import runpy`，再用 `SWAG = runpy.run_path("Templates/Data Structures/SWAG.py")["SWAG"]` 按路径加载。

[专项优化与开关](#专项优化与开关) · [三批升级与可选扩展](#三批升级与可选扩展) · [18 组双语新增模板](#双语新增模板) · [模卷积与形式幂级数](#模卷积与形式幂级数) · [Linux PyPy3 的 16 项优化](#linux-pypy3-优化) · [PyPy3 优化和递归深度](#pypy3-与递归深度) · [查看 15 项进阶接口](#进阶接口速查) · [直接查看离线查询、数位 DP、可持久化结构等新增模板](#新增模板速查)

## 静态树与低内存选项

**只建一次树**时，`HLD(n, peel=True)` 和 `TreeDecompose(n, peel=True)` 用邻居编号异或值与度数剥叶，省去邻接表。按剥叶逆序分配连续子树区间，重儿子紧跟父节点。构造和预处理均为 O(n)，队列和区间游标复用反查表与深度表。两种模式都保留原有查询接口。

- [HLD](Graph/HLD.py) 顶点从 0 开始，[TreeDecompose](Graph/TreeDecompose.py) 顶点从 1 开始。都先调用 `add_edge(u, v)` 添加 n−1 条无向边，再调用一次 `build(root)`。剥叶模式默认采用 32 位索引，传 `narrow=False` 改回列表。需要稳定的插入顺序、原始邻接表或多次换根构建时保留原模式。`compact=True` 与 `peel=True` 互斥。
- 编号和并列重儿子的选择可能随模式变化。使用当前实例给出的编号放置点权和边权。建好后仍能用 `rooted_parent`、`rooted_size` 和 `rooted_lca` 查询临时根。
- [普通树形 DP](Graph/Graph.py) 可以使用 `t = TopSort_Tree(n, peel=True)`。加边后调用 `order = t.sort(root)`。按 `order` 从子向父累加，根在最后且 `t.parent[root] == -1`。需要连续子树区间时调用 `tin, tout = t.subtree_intervals(order)`，区间为 0 基 `[tin[u], tout[u])`。剥叶顺序本身不保证子树连续，保留返回的原顺序用于分配区间。
- 1 基 TreeDecompose 的默认建树也会借用反查表做队列。[CSR](Graph/CSR.py)、HLD 的 CSR 模式、ACL 的 SCC 与 2SAT 倒序写边，复用行边界，保持原邻边顺序。

### 读入与回收

[Fast IO](Fast%20IO.py) 的行接口和 `solve(testcase)` 保持不变。非交互整数输入可以在所有测试用例外创建一次 `next_int = make_int_reader()`，按需调用 `next_int()`。默认使用 64 KiB 的 `readinto` 缓冲，接受带正负号的十进制整数，读尽抛出 `EOFError`。它会预读，不能和行读取器交替使用。需要按行区分数组时用 `LII()`，整行下标减一用 `LGMI()`。

`make_int_reader(gc_interval=2048)` 按读入的整数数量推进增量回收。默认值 0 关闭这个选项。也可按自己的批次单独调用 `gc_step()`，PyPy 支持时推进一步，其他实现尝试回收最年轻的一代。两种策略选其一即可。频繁回收可能增加耗时，适合先在内存受限的输入上对照测量。

### 32 位索引

下面的接口新增关键字 `narrow=True`。默认继续使用列表。只压缩已知范围的索引、计数和标记，保留业务权值与回调结果原有的数值范围。

| Template | Packed storage |
|---|---|
| [LCA、LCA2](Graph/Graph.py) | 倍增表，含 `from_csr(g, narrow=True)` |
| [虚树](Graph/Auxiliary%20Tree.py) | 欧拉序、首次出现位置、深度和 RMQ 表，可与 `compact=True` 同用 |
| [DSU on Tree](Graph/DSU%20on%20Tree.py) · [树上莫队](Offline/Tree%20Mo.py) | 遍历顺序、树结构索引和区间端点，树上莫队还包括倍增表 |
| [并查集](Data%20Structures/UnionFind.py) · [带权](Data%20Structures/Weighted%20UnionFind.py) · [可回滚](Data%20Structures/Rollback%20UnionFind.py) · [Graph](Graph/Graph.py) · [ACL DSU](../ACL%20by%20shakayami/DSU.py) | 父节点和大小，可回滚版还压缩历史节点，带权版不压缩势差 |
| [ACL SCC](../ACL%20by%20shakayami/SCC.py) · [ACL 2SAT](../ACL%20by%20shakayami/2SAT.py) | 发现时间、低链接值和分量编号，2SAT 按两倍变量数检查容量 |

## 公共优化与单文件用法

下面的 1～10 项沿用原有入口，11～15 项按需使用。每个文件都含所需的辅助逻辑，复制算法时请保留文件末尾的函数。只有主动传入 CSR 对象时才需要准备相应的图。另见 [C++ 对照](../C%2B%2B%20Template/README.md#公共优化与单文件用法)。

| No. | Template | Usage |
|---|---|---|
| 1 | [CSR](Graph/CSR.py) | 传入静态图时，树上莫队、DSU on Tree 和虚树直接按 `offset` 与 `to` 访问邻边，仍可传邻接表。 |
| 2 | [SCC](../ACL%20by%20shakayami/SCC.py) · [2SAT](../ACL%20by%20shakayami/2SAT.py) | 自动压平邻接表，保留边顺序，支持只遍历一次的输入。点编号和弧数需能用无符号 32 位表示。 |
| 3 | [最短路与 LCA](Graph/Graph.py) | `Dijkstra.from_csr(g)`、`LCA.from_csr(g)` 和 `LCA2.from_csr(g)` 绑定只读图。后两者再调用 `build(root)`。[0-1 BFS 与 Dial](Graph/Small%20Weight%20Shortest%20Paths.py) 可直接接收 CSR。 |
| 4 | [Tarjan](Graph/Tarjan.py) · [费用流](Graph/MCMF.py) | 遍历和队列标志使用字节数组，读取状态时用真值判断。 |
| 5 | [批量输出](Fast%20IO.py) | 非交互题用 `write_lines(answers)` 每行一项，`write_ints(values)` 一行多项，默认每 4096 项写出一批。 |
| 6 | [整数排序](Offline/Integer%20Sort.py) | `integer_order(a, reverse=True)` 返回稳定降序下标，`integer_sort(a)` 返回新列表。默认在 PyPy 且至少 32768 项时尝试基数排序。超出有符号机器字或跨度过大的键回到比较排序。 |
| 7 | [普通莫队](Offline/Mo.py) · [带修莫队](Offline/Mo%20with%20Updates.py) · [树上莫队](Offline/Tree%20Mo.py) | `radix=None` 自动选择，`False` 关闭基数排序，`True` 允许小批次也尝试。超宽键有安全回退。 |
| 8 | [Kruskal](Graph/Kruskal.py) · [重构树](Graph/Kruskal%20Reconstruction%20Tree.py) | 同样接受 `radix=`，权值相等时按输入顺序处理，降序重构树也保持稳定。 |
| 9 | [离散化](Offline/Integer%20Sort.py) · [CDQ](Offline/CDQ.py) | `ranks, unique = compress_integers(a)` 得到零基排名和去重升序键。CDQ 的第三维使用相同选择规则。 |
| 10 | [CDQ](Offline/CDQ.py) | 每次归并后按实际接触的树状数组位置数选择稀疏清零或整表重置。 |
| 11 | [超长数组](Fast%20IO.py) | `LII()` 和 `LGMI()` 默认按 64 KiB 自适应读取一行，跨块保留未读完的整数。`LII(source=None, chunk_size=65536, zero_based=True)` 等价于 `LGMI()`。兼容旧名 `read_int_array`。 |
| 12 | [HLD](Graph/HLD.py) | `HLD(n, compact=True)` 暂存端点并在首次 `build(root)` 时转为 CSR。先加完边。可再换根构建，紧凑模式不提供可修改的 `adj` 列表。 |
| 13 | [树状数组](Data%20Structures/Fenwick%20Tree.py) · [ACL BIT](../ACL%20by%20shakayami/BIT.py) | `FenwickTree(n, narrow=True)`、`fenwick_tree.from_values(a, narrow=True)` 和 `HLD(n, narrow=True)` 使用 32 位有符号存储。树状数组每次更新后的内部和也要在范围内。 |
| 14 | [时间戳数组](Data%20Structures/Epoch%20Array.py) | `x = EpochArray(n)` 后用 `x.add(i, delta)`、`x[i]`、`x.clear()`。整数排序可传独立的 `workspace=[]`，跨批次复用同一列表。 |
| 15 | [HLD](Graph/HLD.py) · [虚树](Graph/Auxiliary%20Tree.py) | 建好后调用 `release_adjacency()` 释放原图引用。保留所有查询和虚树构造，HLD 之后不能再加边或重新构建。 |

## 树上莫队与重链剖分

[树上莫队](Offline/Tree%20Mo.py) 可直接传邻接表，保留 `tree_mo(adj, queries, add, remove, answer)`。询问为从 0 开始的点对，包含两个端点和 LCA。回调维护与顺序无关的统计量，初始为空，正常返回后恢复为空。答案按输入顺序返回。需要查询参数时传 `indexed=True`，此时调用 `answer(i)`，i 为原始询问编号。`values=labels` 让增删回调直接收到点权。

已有 [HLD](Graph/HLD.py) 时可用 `tree_mo_hld`，沿重链连续移动。只建一次树且不再访问邻接表时可选剥叶模式。需要反复建树时用 `HLD(n)`。下面的调用需要同时复制两份模板。

```python
tree = HLD(n, peel=True)
for u, v in edges:
    tree.add_edge(u, v)
tree.build(0)
result = tree_mo_hld(tree, queries, add, remove, answer, indexed=True, values=labels)
```

- `light_first=False` 可以关闭轻子树优先排序，重链的存储位置不变。可用 `block_size` 指定块宽。实际收益取决于树形和询问分布。
- 统计路径上出现次数位于闭区间的标签种数，可用 `tree_mo_frequency(adj, labels, bands)` 或 `tree_mo_frequency_hld(tree, labels, bands)`。每条询问为 `(u, v, lo, hi)`，需要 `1 <= lo <= hi <= n`，标签为 `[0,n]` 内的整数。其他统计量请使用普通回调。

## 专项优化与开关

编号与下方 [18 组双语模板](#双语新增模板) 一致。原有调用方式继续生效，下面列出默认行为及新增参数。另见 [GCC 版用法](../C%2B%2B%20Template/README.md#专项优化与开关)。

| No. | Template | Default | Options |
|---|---|---|---|
| 1 | 动态连通性 | 没有跨查询的边删除时按首次激活顺序扫描，并查集可压缩路径。其余情况使用时间线段树和回滚。 | 自动选择，多次 `solve()` 不修改事件记录。 |
| 2 | Segment Tree Beats | 区间操作复用 O(log n) 个栈槽，避免在遍历中反复创建元组。 | 适用于整数，不要求修改调用。 |
| 3 | 换根 DP | 叶子和只有一个子节点的非根顶点跳过前缀表。 | 保留原始邻边顺序，可用于非交换合并。 |
| 4 | Kruskal 重构树 | 原始点只存直接父节点，内部节点按实际高度建倍增表。 | 查询编号、孤点及并列权值的处理方式不变。 |
| 5 | 整体二分 | 当 `8*q <= steps` 时复用桶，仅清除有查询的桶。 | 密集时继续整批初始化。 |
| 6 | 函数图 | 默认最坏 O(log(D+2)) 查询距离，D 为最长入环距离。 | 大量距离查询可先调 `g.prepare_distances()`，O(n) 建反向树的 DFS 序，保留两个长度 n 的数组后每次 O(1)。`g.prepare_distances(False)` 释放。 |
| 7 | DSU on Tree | 默认逐点调用 `remove(v)`。 | 若可整批清空，传 `clear=reset`。无参的 `reset()` 必须清空所有统计量。需要逐点副作用时保持默认。 |
| 8 | 带修莫队 | `block_size=None` 或 `"auto"` 使用启发式块长。n ≥ 1024、查询数至少为 ⌊n/2⌋、修改数至多为查询数的 1/16 时考虑缩小块长。 | 只预读由列表或元组组成的列表或元组。单次迭代的输入沿用原策略。正整数始终优先，原块长为 `max(1,round(n**(2/3)))`。 |
| 9 | 分治 DP | 默认输出的无效前缀填 `None`。 | 确定只用整数时可传 `fill=0` 保持整型列表。只读下标 `first..n`，可与 `return_argmin=True` 同用。 |
| 10 | 稀疏二维树状数组 | 普通 `add(x,y,delta)` 按需二分。 | `ft.prepare_updates(points)` 缓存已登记坐标的更新路径，按传入顺序从 0 编号，重复点可有不同 ID。省略参数时按建树时首次出现的顺序去重。使用 `ft.add_by_id(i,delta)`，`ft.release_updates()` 仅释放缓存。预处理 k 个点需 O(k log² n) 时间、O(k log n) 额外空间，适合多轮更新。 |
| 11 | 回文树 | ASCII 字符串、bytes 和 bytearray 自动打包转移键。遇到不适用的符号时一次性转回通用字典。 | 流式输入可用 `PalindromicTree(compact=True)` 从打包模式开始。传 `compact=False` 强制通用模式。 |
| 12 | 圆方树 | 森林构建后释放原图和 DFS 临时数组，再建立查询索引。 | 构造后仍能直接读 `adj`。 |
| 13 | Dial | 边权上限 ≤ 62 时用一个非负机器整数标记活跃桶并跳过空距离。更大上限使用循环桶。 | 0/1 权可直接使用 `zero_one_bfs`。 |
| 14 | 矩形并 | 自底向上更新覆盖长度和段数，默认按需计算跨度。 | `rectangle_union(rectangles,cache_spans=True)` 额外缓存每个树节点的跨度，空间 O(n)。普通坐标优先用默认值。 |
| 15 | 树上莫队 | 欧拉序按需建倍增表，纯链使用区间莫队。 | 传入已构建的 HLD 可省去倍增表，额外空间 O(n+q)。 |
| 16 | SWAG | `front()` 直接查看最早元素，最坏 O(1)，首次弹出时才倒栈。 | `prod()` 保留合并顺序。 |
| 17 | Slope Trick | 求值只扫描产生贡献的一侧堆，更新仍用 `heappushpop`。 | 最优区间内求值 O(1)，其余最坏 O(n)。 |
| 18 | 平面最近点对 | 分治子段不超过 8 个点时直接枚举。 | 同距可能返回不同的最优点对，仍为原下标且 i < j。 |

### 重复更新示例

以下代码假定已复制 `SparseFenwick2D`。给 `prepare_updates` 传入与业务下标对应的序列即可保留重复坐标的独立编号。

```python
points = [(2, 3), (4, 5), (2, 3)]
ft = SparseFenwick2D(points)
ft.prepare_updates(points)
for i, delta in updates:
    ft.add_by_id(i, delta)
total = ft.rect(0, 0, 5, 6)
ft.release_updates()
```

## 三批升级与可选扩展

下表按本次的 Python 编号排列。1～15 保留常用调用形式，16～21 均须显式启用。另见 [GCC 版 18 项](../C%2B%2B%20Template/README.md#三批升级与可选扩展)。

| No. | Template | Usage |
|---|---|---|
| 1 | [平面几何](Geometry/Geometric.py) · [凸包](Geometry/ConvexHull.py) | 整数方向保留精确判定，浮点直线按方向尺度处理。比较直径用 `hull.diameter_squared()`，`diameter()` 在最后开一次方。 |
| 2 | [离线去重](Offline/Offline%20Distinct.py) | `offline_distinct(a,queries)` 只扫到最大右端点。只有出现重复值时才在树状数组上标记上次出现的位置。 |
| 3 | [ACL LazySeg](../ACL%20by%20shakayami/LazySeg.py) | 合并左右边界重叠的祖先，减少重复下推和标记合成。仍按先旧后新顺序合成。 |
| 4 | [最短路](Graph/Graph.py) · [CSR](Graph/CSR.py) | 单目标用 `g.query(s,t,need_path=True,target_only=True)`，不改写已有的 `distance`、`prev`。静态图可用 `Dijkstra.from_csr(csr,packed=True)`。堆打包要求非负整数权。 |
| 5 | [LCA 与 LCA2](Graph/Graph.py) | 按实际树高建立倍增表。兼容读取 `fa[v][j]`，第一次访问会额外生成旧布局的副本，改动副本不影响查询。 |
| 6 | [SortedList](Data%20Structures/SortedList.py) | 大量删除后合并过小的相邻块，碎片过多时重新分块。 |
| 7 | [Tarjan](Graph/Tarjan.py) | `Tarjan.get_pdcc(n,adj)` 提取点双连通分量时减少重复收集顶点。无向邻接表须包含两个方向。 |
| 8 | [可回滚并查集](Data%20Structures/Rollback%20UnionFind.py) | 每次成功合并只记录被挂接的根。保存 `t = uf.snapshot()`，按需调用 `uf.rollback(t)`。 |
| 9 | [WaveletMatrix](Data%20Structures/Wavelet%20Tree.py) | 只查顺序统计时用 `WaveletMatrix(a)`，无权构造直接划分压缩后的键。需要区间权值和再传 `weight`。 |
| 10 | [费用流](Graph/MCMF.py) · [ACL 费用流](../ACL%20by%20shakayami/MCMF.py) | 连续增广复用有效势能，按本轮访问范围清理工作数组。使用 `add_edge` 或 `reset_flow` 修改网络，以便同步使缓存失效。 |
| 11 | [Bitset](Data%20Structures/Bitset.py) | `shift_or(k)`、`shift_or_right(k)`、`shift_and(k)` 就地完成移位和合并，最后一个使用左移。位宽固定。 |
| 12 | [子集卷积](DP/SOS%20DP.py) | `subset_convolution(a,a,mod)` 在模运算下利用对称性，`low_memory=True` 同样适用。自乘传同一个对象。 |
| 13 | [莫比乌斯变换](Math/Mobius.py) | 对相同上界先取 `p = divisor_primes(n)`，再给 `mobius_transform` 和 `invert_with_mobius` 传 `primes=p`。长度为 n+1，位置 0 留空。 |
| 14 | [AC 自动机](String/AC%20Automation.py) | `ac.iter_occurrences(text)` 按匹配结束位置流式产生 `(id,end)`。Python 的 end 是从 0 开始的末字符位置，C++ 回调给出起点。 |
| 15 | [点分治](Graph/Centroid%20Decomposition.py) | `clear()` 只清空标记影响的重心，保留已建分解。 |
| 16 | [可选 · 在线匹配计数](String/AC%20Automation.py) | `c = ACOccurrenceCounter(patterns)` 固定非空小写模式，逐字符 `c.extend(ch)`，`c.occurrences(i)` 按输入下标查重叠次数，两者均 O(log S)，S 为自动机状态数。重复模式各有编号。可传 `compact=True`，`reset()` 清空文本。 |
| 17 | [可选 · 复用后缀排名](String/Suffix%20Array.py) | `SuffixIndex(s,reuse_rank=True)` 直接保留 Kasai 使用的逆排名表，已有后缀数组可传 `sa=sa`。 |
| 18 | [可选 · 共享变换](Math/Linear%20Recurrence.py) | `linear_recurrence(initial,coeff,k,ntt=f)` 和 `bostan_mori(P,Q,k,ntt=f)` 接受下文同模数的 NTT、FFT 或 FPS 实例。不可同时传 `convolution`。大规模时复用频谱，其余走普通卷积。 |
| 19 | [可选 · 分块矩阵](Math/Matrix.py) | 整数矩阵且左矩阵有正整数模数时用 `A.multiply_blocked(B,block_size=32)` 或 `A.matrix_power(k,block_size=32)`。小矩阵可保留默认路径。 |
| 20 | [可选 · 数位前缀表](DP/Digit%20DP.py) | 构造时指定 `states=S`，调用 `dp.prepare_suffix(D,prefix_sums=True)`。每个缓存状态、每个剩余长度额外存 10 个计数，包含尚未开始的状态。每位只累加一次。传 `False` 释放额外表，传 D=0 释放全部。 |
| 21 | [可选 · 分块读写](Fast%20IO.py) | `it = scan_ints()` 跨行读取整数，后续一直用 `next(it)`。它会预读，同一输入流不要混用逐行函数。按行读数组仍用 `LII()` 或 `LGMI()`。非交互题可用 `write_lines(values,batch_size=4096)`。保留 `solve(testcase)` 和默认的 `range(1)`。 |

## 双语新增模板

这 18 项均可独立复制。顶点、边、下标从 0 开始，数组和坐标范围默认左闭右开。表中省略 C++ 的 `cp::`，类型与数值范围见 [C++ 使用说明](../C%2B%2B%20Template/README.md#双语新增模板)。

| No. | Algorithm | Python | C++ | Usage |
|---|---|---|---|---|
| 1 | 离线动态连通性 | [Dynamic Connectivity](Offline/Dynamic%20Connectivity.py) | [dynamic_connectivity](../C%2B%2B%20Template/Offline/dynamic_connectivity.hpp) | `DynamicConnectivity(n)` 依次记录无向边 `add(u,v)`、`remove(u,v)` 和查询 `same(u,v)`、`size(u)`、`count()`。`solve()` 按查询顺序返回答案。重边每次只删一条。 |
| 2 | 区间最值更新 | [Segment Tree Beats](Data%20Structures/Segment%20Tree%20Beats.py) | [segment_tree_beats](../C%2B%2B%20Template/Data%20Structures/segment_tree_beats.hpp) | `SegmentTreeBeats(a)` 支持 `range_chmin`、`range_chmax`、`range_add` 和 `range_sum`、`range_min`、`range_max`。非空数组用 2n−1 个节点，q 次操作总计 O((n+q) log²(n+2))。 |
| 3 | 换根 DP | [Rerooting DP](Graph/Rerooting%20DP.py) | [rerooting_dp](../C%2B%2B%20Template/Graph/rerooting_dp.hpp) | `rerooting_dp(n,edges,identity,merge,lift,finish)`。按输入顺序合并邻边，`finish(aggregate,u)` 返回点值，`lift(value,u,v,id)` 沿第 id 条边传递。`merge` 须满足结合律。 |
| 4 | Kruskal 重构树 | [Kruskal Reconstruction Tree](Graph/Kruskal%20Reconstruction%20Tree.py) | [kruskal_reconstruction_tree](../C%2B%2B%20Template/Graph/kruskal_reconstruction_tree.hpp) | `KruskalReconstructionTree(n,edges)` 接受 `(u,v,w)`，默认升序合并。`bottleneck(u,v)` 求瓶颈权，`component_size(u,limit)` 查阈值连通块大小。第 3 个参数为真时改为降序。 |
| 5 | 整体二分 | [Parallel Binary Search](Offline/Parallel%20Binary%20Search.py) | [parallel_binary_search](../C%2B%2B%20Template/Offline/parallel_binary_search.hpp) | `parallel_binary_search(q,steps,reset,apply,check)`。`reset()` 清空，`apply(i)` 加入事件 i，`check(j)` 判断查询 j。谓词须单调，答案为最早成立的前缀长度，永不成立返回 `steps+1`。 |
| 6 | 基环内向树 | [Functional Graph](Graph/Functional%20Graph.py) | [functional_graph](../C%2B%2B%20Template/Graph/functional_graph.hpp) | `FunctionalGraph(nxt)` 每点恰有一个后继。`jump(u,k)` 走 k 步，`distance(u,v)` 求最短步数，`meeting_time(u,v)` 求同步出发首次相遇的时刻。 |
| 7 | 树上启发式合并 | [DSU on Tree](Graph/DSU%20on%20Tree.py) | [dsu_on_tree](../C%2B%2B%20Template/Graph/dsu_on_tree.hpp) | `dsu_on_tree(adj,add,remove,answer)`。`add(v)`、`remove(v)` 增删顶点贡献，`answer(u)` 获取子树统计快照。初始和结束时统计结构均为空。 |
| 8 | 带修莫队 | [Mo with Updates](Offline/Mo%20with%20Updates.py) | [mo_with_updates](../C%2B%2B%20Template/Offline/mo_with_updates.hpp) | `mo_with_updates(a,ops,add,remove,answer)`。Python 以 `(0,i,x)` 赋值、`(1,l,r)` 查询，C++ 用 `MoOperation<T>::set` 和 `query`。增删回调接收 `(i,value)`，`answer()` 返回快照。 |
| 9 | 分治优化 DP | [Divide and Conquer DP](DP/Divide%20and%20Conquer%20DP.py) | [divide_conquer_dp](../C%2B%2B%20Template/DP/divide_conquer_dp.hpp) | `divide_conquer_dp(previous,cost,first)` 求一层 `min(previous[l]+cost(l,r))`，其中 `first-1 <= l < r`。要求最左最优决策单调。Python 传 `return_argmin=True` 同时返回分割点。 |
| 10 | 稀疏二维树状数组 | [Sparse Fenwick 2D](Data%20Structures/Sparse%20Fenwick%202D.py) | [sparse_fenwick_2d](../C%2B%2B%20Template/Data%20Structures/sparse_fenwick_2d.hpp) | `SparseFenwick2D(points)` 先登记可能更新的坐标。`add(x,y,delta)` 点加，`prefix(x,y)` 统计横纵坐标均严格小于边界的点，`rect(x1,y1,x2,y2)` 查半开矩形。 |
| 11 | 回文树 | [Palindromic Tree](String/Palindromic%20Tree.py) | [palindromic_tree](../C%2B%2B%20Template/String/palindromic_tree.hpp) | `PalindromicTree(text)` 可继续 `extend(ch)`。`distinct_count()` 统计不同回文，`total_occurrences()` 包含重叠，`longest()` 给出最长回文区间，`frequencies()` 按节点返回次数。有效节点从 2 开始。 |
| 12 | 圆方树 | [Block Cut Tree](Graph/Block%20Cut%20Tree.py) | [block_cut_tree](../C%2B%2B%20Template/Graph/block_cut_tree.hpp) | `BlockCutTree(n,edges)` 传无向边对。`is_cut(u)` 查割点，`same_block(u,v)` 查是否同一块，`connected_without(u,v,x)` 查删去顶点 x 后是否连通。 |
| 13 | 小整数权最短路 | [Small Weight Shortest Paths](Graph/Small%20Weight%20Shortest%20Paths.py) | [small_weight_shortest_paths](../C%2B%2B%20Template/Graph/small_weight_shortest_paths.hpp) | `zero_one_bfs(adj,sources)` 处理 0/1 权，`dial(adj,sources,max_weight)` 处理有界非负整数权。邻接项为 `(v,w)`，支持单源或多源，返回距离和父节点，不可达均为 −1。 |
| 14 | 矩形并 | [Rectangle Union](Geometry/Rectangle%20Union.py) | [rectangle_union](../C%2B%2B%20Template/Geometry/rectangle_union.hpp) | `rectangle_union(rectangles)` 输入整数 `(x1,y1,x2,y2)`，返回并集的面积和周长。忽略零面积矩形，周长计入孔洞边界。 |
| 15 | 树上莫队 | [Tree Mo](Offline/Tree%20Mo.py) | [tree_mo](../C%2B%2B%20Template/Offline/tree_mo.hpp) | `tree_mo(adj,queries,add,remove,answer)` 处理无向树上的点对路径，两端都计入。可选 `indexed=True`、`values=labels`，已有 HLD 时见[重链用法](#树上莫队与重链剖分)。 |
| 16 | 滑动窗口聚合 | [SWAG](Data%20Structures/SWAG.py) | [swag](../C%2B%2B%20Template/Data%20Structures/swag.hpp) | `SWAG(op,identity)` 用 `push(x)`、`front()`、`pop()` 操作队列，`prod()` 按队首到队尾顺序合并。运算只需满足结合律，空队列返回单位元。 |
| 17 | 斜率技巧 | [Slope Trick](DP/Slope%20Trick.py) | [slope_trick](../C%2B%2B%20Template/DP/slope_trick.hpp) | `SlopeTrick()` 从零函数开始。`add_abs(a)` 加绝对值项，`minimum()` 取最小值，`argmin()` 取最优区间。`window_min(low,high)` 在 `x-high <= y <= x-low` 上取最小值。 |
| 18 | 平面最近点对 | [Closest Pair](Geometry/Closest%20Pair.py) | [closest_pair](../C%2B%2B%20Template/Geometry/closest_pair.hpp) | `closest_pair(points)` 接收整数坐标对。返回最小距离平方和两个原始下标 `i < j`。少于两点时返回 `None` 或 `nullopt`。 |

## 模卷积与形式幂级数

[Templates NTT](Math/FFT.py)、[ACL FFT](../ACL%20by%20shakayami/FFT.py) 和 [ACL FPS](../ACL%20by%20shakayami/FPS.py) 各自可单文件使用。三个入口都按低次到高次传系数。默认模数为 998244353，ACL FFT 需要显式传入模数。下表中的 `f` 可以是 `NTT()`、`FFT(998244353)` 或 `FPS()`，形式幂级数运算只在 `FPS` 中提供。另见 [C++ 对照](../C%2B%2B%20Template/README.md#模卷积与形式幂级数)。

| No. | API | Usage |
|---|---|---|
| 1 | `butterfly(a)`、`butterfly_inv(a)` | 基 4 合并两层蝶形，奇数层再做一层基 2。正变换输出位逆序，逆变换结果放大 len(a) 倍。需要自然顺序和归一化逆变换用 Templates 的 `ntt(a,inverse=True)`。 |
| 2 | `convolution(a,b)` | 结果长度刚过二次幂且尾项很少时，自动用较短循环卷积并还原高位。空因子返回空列表。自乘时传同一个对象。 |
| 3 | `reuse=True` | 可复用两个工作列表。PyPy 写入前先取模，避免超大整数拖慢后续调用。`release_workspace()` 清掉这两个列表，已返回的结果不受影响。 |
| 4 | `power(a,k,n)` | 取前 n 项，k 非负，零次幂定义为 1。一次幂直接截断，低次幂用截断乘法。 |
| 5 | `inv(a,n)`、`log(a,n)`、`exp(a,n)` | 默认对不超过 32 个有效系数的短多项式用递推。常数项分别要求非零、1、0。精度 n 为输出项数，须在 0 到模数之间。 |
| 6 | `exp(a,n)`、`sqrt(a,n)` | 倍增末尾只差少量系数时直接补算。大规模指数运算只求新增的高次项。开方选择较小首项根，无法确定的高次项补零。 |
| 7 | `direct_cutoff` | 默认根据短边、系数上界、变换规模及自乘选择路径。PyPy 下长而稠密的直接乘法会合并四行乘积。手动传非负整数按短边覆盖，0 表示普通卷积在长度合法时使用 NTT。 |
| 8–9 | `divmod(a,b)` | 非零除式。短除法逐项取模，长除法在能省去一层变换时自动使用循环卷积修正余数，长商只取所需低位。商、余数去掉高位零，零多项式返回 `[]`。 |
| 10 | `kernel = f.prepare_kernel(a,max_length)` | **可选**。保存固定因子 a 的快照。每次 `kernel.convolve(b)` 要求 `len(b) <= max_length`。按这个上限补齐的长度 z 必须支持 NTT，快照占 O(z)，适合固定因子和规模相近的多次乘法。 |
| 11 | `multipoint(a,xs)`、`interpolate(xs,ys)` | 多点求值允许重复点，插值要求各点模意义下互异。求值按需构建根乘积，插值复用根工作区。 |
| 12 | `cache_roots=True` | **可选**。在构造时开启，按需缓存正逆旋转因子。额外空间 O(历史最大变换长度)。`release_roots()` 只清旋转表，下一次按需重建。默认仅保留对数规模的旋转增量。 |

### 新增算法用法

- **多项式平移**　`fps.taylor_shift(a,c)` 返回 f(X+c) 的升幂系数，长度与 a 相同，要求 len(a) 不超过模数。使用一次卷积。
- **等比点求值**　`fps.geometric_eval(a,start,ratio,count)` 依次返回 f(start·ratioⁱ)，i 从 0 到 count−1。允许公比为零及重复点。长输入使用长度为 len(a)+count−1 向上取二次幂的循环卷积。
- **[线性递推](Math/Linear%20Recurrence.py)**　`linear_recurrence(initial,coeff,k)` 求第 k 项，从 0 编号。初值和系数均为 d 项，递推式为 `a[i] = sum(coeff[j] * a[i-1-j] for j in range(d))`。例如 `linear_recurrence([0,1],[1,1],k)` 求第 k 个斐波那契数。
- **[Bostan–Mori](Math/Linear%20Recurrence.py)**　`bostan_mori(P,Q,k)` 求 P(X)/Q(X) 的第 k 次系数，要求 Q[0] 在模意义下可逆。两个递推入口默认模数 998244353，可传 `mod`。默认直接乘法约 O(d² log(k+2))，传入同模数的 `convolution=fps.convolution` 可用快速卷积。
- **[不相交稀疏表](Data%20Structures/Disjoint%20Sparse%20Table.py)**　`table = DisjointSparseTable(a,op,identity)` 预处理静态序列，`table.prod(l,r)` 按原顺序合并半开区间，空区间返回单位元。只要求结合律，可用于矩阵乘法或仿射变换复合。建表 O(n log n) 次合并，单次查询至多合并一次。

## 先看下标和区间

| Template | Indexing | Usage |
|---|---|---|
| [FenwickTree](Data%20Structures/Fenwick%20Tree.py) | 1 基，闭区间 | `build(arr)` 接受长度为 n 的普通列表。单点加用 `update(i, delta)`，区间和用 `range_query(l, r)`。前缀二分要求每项非负。 |
| [ACL BIT](../ACL%20by%20shakayami/BIT.py) | 0 基，左闭右开 | `fenwick_tree(n)` 建空树，`add(i, x)` 单点加，`sum(l, r)` 求和。 |
| [SparseTable](Data%20Structures/SpraseTree.py) | 0 基，闭区间 | 静态查询用 `SparseTable(a, min)`、`max` 或 `gcd`。运算必须满足结合律和幂等性。统一调用 `query(l, r)`，不要依赖内部表布局。 |
| [ACL SegTree](../ACL%20by%20shakayami/SegTree.py) · [LazySeg](../ACL%20by%20shakayami/LazySeg.py) | 0 基，左闭右开 | `prod(l, r)` 合并区间。区间更新用 `apply(l, r, f)`。懒标记按 `composition(new, old)` 先旧后新，区间加求和时可启用 `bounds=True` 由端点计算长度。 |
| [Presum2D](Data%20Structures/2DPresum.py) | 0 基，两端都含 | `query(x1, y1, x2, y2)` 依次传入两角的行、列。 |
| [WaveletMatrix](Data%20Structures/Wavelet%20Tree.py) | 0 基，左闭右开 | `quantile(l, r, k)` 的最小值对应 k=0。区间数值求和时构造 `WaveletMatrix(a, weight=a)`。 |
| [HLD](Graph/HLD.py) · [TreeDecompose](Graph/TreeDecompose.py) | 前者顶点 0 基，后者 1 基。两者 DFS 序均为 1 基 | `get_path(u, v)` 保留路径方向。可交换运算接 ACL 线段树时，将每段 (a, b) 转为 `prod(min(a,b)-1, max(a,b))`。非交换运算还需处理逆序。 |
| [Python HLD](Graph/HLD.py) · [C++ HLD](../C%2B%2B%20Template/Graph/hld.hpp) | 两版顶点均为 0 基。点权分别放在 `dfs_num[u]-1` 和 `pos[u]` | 建树后，`subtree(u)` 返回 0 基半开区间。路径求和、取 GCD 或区间加可用 `visit_path_unordered(u,v,visit)`，回调接收 `(l,r)`。有方向要求时用 `visit_path`，回调多接收 `reversed`。边权放在较深端点，给路径或子树接口的末参数 `edges` 传真值即可排除路径 LCA 或子树根。 |
| [KMP](String/KMP.py) · [后缀数组](String/Suffix%20Array.py) | KMP 起点 1 基，后缀数组起点 0 基 | `KMP(text, pattern).search()` 与 `find_all_occurrences(text, pattern)` 都保留重叠匹配。 |
| [AC 自动机](String/AC%20Automation.py) | 0 基，返回匹配末端 | 模式和文本限 a–z。先用 `node = ac.insert_string(pattern, pattern_id)`，全部插完再查询。次数取 `ac.search(text)[node]`，位置按 ID 从 `ac.find_all_occurrences(text)` 取。 |
| [Hash](Hash.py) · [StringHash](String/String.py) | 均为 0 基 | `GetHash(l, r)` 右端不含，`get_hash(l, r)` 右端包含。哈希可能碰撞，需要确定性答案时用直接比较、KMP 或后缀数组。 |

## PyPy3 与递归深度

这些模板不调整 `sys.setrecursionlimit()`。树或图的深度可以等于节点数，相关遍历用显式栈或队列。`bootstrap` 仍可供旧的生成器代码使用，树剖和 Tarjan 内部已不依赖它。自己传入的回调如果递归，仍需单独考虑深度。

[SA-IS](String/Suffix%20Array.py) 和 [ACL SA-IS](../ACL%20by%20shakayami/String.py) 的递归子问题规模至多减半，[CDQ](Offline/CDQ.py) 每次对半分治。三者在百万规模下递归最多约 21 层。[替罪羊树](Data%20Structures/ScapeGoatTree.py) 依靠平衡条件保持对数高度，[vEB](Data%20Structures/VEBTree.py) 每层将键位宽约减半，64 位键最多约 7 层。

下表按本轮 Python 优化清单排列。常用接口默认保留。需要显式启用的功能在表中给出了入口。

| No. | Template | Usage |
|---|---|---|
| 1 | [HLD](Graph/HLD.py) · [TreeDecompose](Graph/TreeDecompose.py) · [Tarjan SCC](Graph/Tarjan_SCC.py) | 建树、按方向回调和强连通分量遍历均迭代完成。下标规则见上表。 |
| 2 | [Matrix](Math/Matrix.py) | 整数模乘按操作数上界确定累加批次，小数值仍在行末取模。`gauss_float` 使用按列缩放的容差，病态矩阵仍有浮点误差。 |
| 3 | [IntBitset](Data%20Structures/Bitset.py) | 子集和用 `b = IntBitset(limit + 1, 1)`，对每个非负权重执行 `b.shift_or(w)`。`b[i]` 查可达性，`int(b)` 取整型值。频繁单点修改用原 `Bitset`。 |
| 4 | [DigitDP](DP/Digit%20DP.py) | 连续状态用 `DigitDP(initial, step, accept, mod, states=S)`，会预计算全部 S 个状态对 0 到 9 的转移，结果限 `0..S-1` 或 `None`。省略 `states` 保留按需缓存的字典版本。两者均逐位迭代，超长界限优先传十进制字符串。 |
| 5 | [ACL MF](../ACL%20by%20shakayami/MF.py) · [ACL MCMF](../ACL%20by%20shakayami/MCMF.py) | `get_edge(i)` 和 `edges()` 仍返回字典快照。内部 `g[u][i]` 是残量边对象，字段用 `.to`、`.rev`、`.cap` 和费用流的 `.cost` 访问，也兼容 `edge["cap"]` 等按字段名读写。 |
| 6 | [SOS DP](DP/SOS%20DP.py) | 模卷积在点乘、逆变换和子集卷积累加时控制中间值。`mod=None` 保留整数精确运算。 |
| 7 | [RangeFenwickTree](Data%20Structures/Fenwick%20Tree.py) | `RangeFenwickTree(n)` 建零数组，`RangeFenwickTree.from_values(a)` 线性建树。`range_add(l,r,d)`、`range_sum(l,r)` 和 `prefix_sum(r)` 均用 0 基半开区间，耗时 O(log n)。 |
| 8 | [NTT](Math/FFT.py) · [ACL FFT](../ACL%20by%20shakayami/FFT.py) · [ACL FPS](../ACL%20by%20shakayami/FPS.py) | PyPy 下自动考虑系数界、补齐长度和自乘。保留 `direct_cutoff` 和 `reuse`。不支持的变换长度按下方卷积限制处理。 |
| 9 | [Mo](Offline/Mo.py) | `mo_frequency_sums` 用 O(n) 额外空间预压缩计数下标，`contribution` 收到的仍是原始值。 |
| 10 | [PersistentSegmentTree](Data%20Structures/Persistent%20Segment%20Tree.py) | `from_prefixes(a)` 迭代复制前缀路径。`add` 和 `set` 仍能从任意版本分叉。 |
| 11 | [扩展 Z 匹配](String/Suffix%20Array.py) | `find_all_occurrences(text, pattern)` 只为模式建表。辅助空间 O(m)，m 为模式长度，另计返回结果。 |
| 12 | [ACAutomaton](String/AC%20Automation.py) | `search` 和整数权重的 `match_weight` 在单次循环中完成状态转移和累计，仍保留重叠匹配。 |
| 13 | [Dijkstra](Graph/Graph.py) | 默认使用二元组堆。可选 `Dijkstra(n, packed=True)` 直接打包堆元素，通过 `add_edge` 加非负整数权边。距离很大时打包可能变慢。 |
| 14 | [ACL BIT](../ACL%20by%20shakayami/BIT.py) | 可选 `fenwick_tree.from_values(a)` 在线性时间复制并建树，原 `fenwick_tree(n)` 仍建零数组。 |

### 同一规则下的重复查询

- **[数位 DP](DP/Digit%20DP.py)**　指定 `states=S` 后，可用 `dp.prepare_suffix(D)` 缓存剩余位数为 0 到 D−1 时的方案数。预处理 O(10SD) 次运算、O(SD) 个计数。原 `count_range`、`count_up_to` 对 D 位以内的界限只需 O(10D) 次运算，更长的界限仍用滚动数组。`dp.prepare_suffix(0)` 释放缓存。精确计数的大整数位数会随 D 增长。
- **[后缀数组](String/Suffix%20Array.py)**　大量 LCP 或子串比较可先调用 `index.prepare_rmq(masks=True)`。每个相邻 LCP 额外存一个 32 位掩码，省去查询两端的切片。默认仍按需构建块间表。
- **[费用流](Graph/MCMF.py) 和 [ACL MCMF](../ACL%20by%20shakayami/MCMF.py)**　自动优先处理零约化费用边，保留原有调用方式。多个解费用相同时，具体边流量可能变化。
- **[ACL FPS](../ACL%20by%20shakayami/FPS.py)**　`inv(a,n)` 在倍增时复用频域结果。`FPS(reuse=True)` 还可跨调用复用工作区，返回值仍是独立列表。

## Linux PyPy3 优化

第 **5、6、14、16** 项默认关闭，按需传入下表中的关键字参数。对应的 8 项 C++ 用法见 [C++ 对照表](../C%2B%2B%20Template/README.md#python-优化对照)。

| No. | Template | Usage |
|---|---|---|
| 1 | [Bitset](Data%20Structures/Bitset.py) | 每块存 63 位。跨块移位先截去会移出的高位，避免中间值超过有符号 64 位。 |
| 2 | [Bitset](Data%20Structures/Bitset.py) | 64 位 PyPy 用分组计数加速 `count`、`and_count`、`or_count`、`xor_count`。只需要交集大小时直接用 `a.and_count(b)`。 |
| 3 | [ImplicitTreap](Data%20Structures/Implicit%20Treap.py) | `prod(l,r)` 和 `reverse_prod(l,r)` 直接合并半开区间内的子树，不拆树。支持非交换运算，期望 O(log n)。 |
| 4 | [WeightedUnionFind](Data%20Structures/Weighted%20UnionFind.py) | 根及其直接子节点跳过路径压缩。精确差值和正模数两种模式均保留。 |
| 5 | [AuxiliaryTree](Graph/Auxiliary%20Tree.py) | **可选**。`AuxiliaryTree(n,edges,root=0,compact=True)` 用分块 RMQ，预处理时间和空间从 O(n log n) 降至 O(n)。LCA 仍为 O(1)，查询密集时默认稀疏表可能更快。 |
| 6 | [ACAutomaton](String/AC%20Automation.py) | **可选**。`ACAutomaton(compact=True)` 每 1024 个状态分配一块无符号整数转移表，适合大词典。`children[u][c]` 仍可用，每行是 `memoryview`，外层不支持切片。节点预算仍可用 `max_nodes` 指定。 |
| 7 | [KMP](String/KMP.py) | `search()` 单趟收集 1 基起点。搜索后首次读取 `matched_len` 会补扫文本并缓存含前导零的长度表。`get_matched_lengths()` 返回去掉前导零的副本。 |
| 8 | [PersistentSegmentTree](Data%20Structures/Persistent%20Segment%20Tree.py) | `from_prefixes(a)` 按不同值个数估算路径长度，一次分配节点池，再裁掉空位。之后仍可用 `add`、`set` 从任意版本分叉。 |
| 9 | [HLD](Graph/HLD.py) | `jump(u,k)` 用数组反查节点。首次读取 `dfs_num_to_node` 才生成 1 基字典，重建时同步。将它用作查询表，改写字典不会改变跳转结果。 |
| 10 | [PositionXorBasis](Data%20Structures/Linear%20Base.py) | `range_can_make(a,queries)` 在 64 位内用数组保存主元和位置。覆盖全部主元的满秩区间可直接判断，超过 64 位仍用稀疏存储。 |
| 11 | [NTT](Math/FFT.py) · [ACL FFT](../ACL%20by%20shakayami/FFT.py) · [ACL FPS](../ACL%20by%20shakayami/FPS.py) | PyPy 直接乘法按系数上界分批取模。卷积内部用配对的正逆蝶形变换省去重排，`NTT.ntt(a,inverse=False)` 的公开顺序不变。保留 `direct_cutoff` 和 `reuse`。 |
| 12 | [Hungarian](Graph/Hungrian.py) | `hungarian(cost,maximize=False)` 用整数维护候选列的松弛量，找到增广路后统一更新势。适用于完整矩形整数权矩阵。 |
| 13 | [Tarjan](Graph/Tarjan.py) | `Tarjan.get_edcc(n,adj)` 在 DFS 父节点数组标记桥，省去桥端点集合。无向重边必须双向存储并保留重复项。 |
| 14 | [差分约束](Graph/Difference%20Constraint.py) · [费用流](Graph/MCMF.py) · [ACL 费用流](../ACL%20by%20shakayami/MCMF.py) | **可选**。`differenceconstraint(n,w,dag=True)` 的 `go()`、`MinCostMaxFlow(n,dag=True)` 和 `mcf_graph(n,dag=True)` 的势初始化优先按拓扑序松弛。无环时此阶段 O(n+m)，有环自动回退。费用流只检查正残量边。 |
| 15 | [TrieArray · TrieNode](String/String.py) | `insert(word)` 在增加节点前检查待建后缀。字符超出 a–z 或数组版节点预算不足时抛出 `ValueError`，不留下部分前缀。 |
| 16 | [Mo](Offline/Mo.py) | **可选**。`mo_frequency_sums(a,queries,f,cache_deltas=True)` 用 n 个增量缓存各值的频次贡献。适合开销较大的纯函数，要求 `f(x,0)==0`。查询很少或回调很便宜时可保留默认。 |

## 几何与大规模输入

以下五项对应 [C++ 的 Linux GCC 优化](../C%2B%2B%20Template/README.md#linux-gcc-优化)。共享增广路前缀和低内存子集卷积默认关闭。

| Template | Usage |
|---|---|
| [Circle](Geometry/Geometric.py) | `a.inter(b)` 从小圆计算交点，两个交点仍按有向圆心连线的左、右侧返回。`ray_inter` 要求方向非零，返回值由近到远。圆相关判定的容差下限为 1e−9。 |
| [MaxFlow](Graph/MaxFlow.py) | 长公共前缀较多时用 `MaxFlow(n, shared=True)`。同一参数适用于 `GomoryHu`、[Dinic](Graph/Dinic.py)、[DinicScaling](Graph/Dinic_Optimized.py) 和 [mf_graph](../ACL%20by%20shakayami/MF.py)。普通稀疏图可保留默认模式。 |
| [WaveletMatrix](Data%20Structures/Wavelet%20Tree.py) | `WaveletMatrix(a, weight=w)` 只保存查询会用到的中间层前缀和。权重可以为负，相同键按输入顺序处理。通过 `range_sum` 和 `range_least_sum` 查询。 |
| [FPS](../ACL%20by%20shakayami/FPS.py) | `interpolate(xs, ys)` 按 32 个点分块，用显式栈合并并释放子树。取点在模意义下必须互异。`multipoint(a, xs)` 允许重复取点。 |
| [子集卷积](DP/SOS%20DP.py) | `subset_convolution(a, b, mod, low_memory=True)` 压缩正变换表。长度 N=2^b 时，每张表从 (b+1)N 缩至 N+bN/2 项。省略 `mod` 可使用精确整数。 |

## 选哪个实现

- **最短路和拓扑排序**　[Graph.py](Graph/Graph.py) 的 Dijkstra 默认加有向非负边。SPFA 默认加无向边，有向边需传 `directed=True`。起点能到达负环时抛出 `ValueError`，不可达终点的查询返回 `(inf, [])`。同一起点多次查询先跑一次 `shortest_path(src)`，再读 `distance[v]`。拓扑排序包含顶点 0，默认源点优先，`sort(reverse=True)` 为汇点优先，有环返回空列表。
- **连通性**　一般并查集用 [UnionFind](Data%20Structures/UnionFind.py) 或 [ACL DSU](../ACL%20by%20shakayami/DSU.py)。[Tarjan](Graph/Tarjan.py) 取 0 基邻接表，强连通分量按汇点优先返回。[ACL SCC](../ACL%20by%20shakayami/SCC.py) 取 0 基边对，按拓扑序返回。[Tarjan_SCC](Graph/Tarjan_SCC.py) 顶点和分量编号都从 1 开始。
- **树和匹配**　[Kruskal](Graph/Kruskal.py) 调用 `kruskal(n, edges)`，边为 `(u, v, weight)`，不连通返回 `None`。多次只处理少数关键点可选[虚树](Graph/Auxiliary%20Tree.py)。[二分图匹配](Graph/Hungrian.py) 中的 `BipartiteMatching` 求最大基数匹配，左右两侧都从 1 编号。带权指派用同文件的 `hungarian`。
- **网络流**　一般最大流用 [ACL MF](../ACL%20by%20shakayami/MF.py) 或 [MaxFlow](Graph/MaxFlow.py)。需要上下界时选 [Dinic](Graph/Dinic.py)，无可行非负流时抛出 `ValueError`。多次调用返回新增流量。[Edmonds–Karp](Graph/Edmond_Karp.py) 用 `EdmondsKarp(n)` 或 `maxflow(source, sink, capacity_matrix)`。[费用流](Graph/MCMF.py) 可有负权边，要求残量网络无负费用环。
- **组合数和同余**　[Factorial](Math/Factorial.py) 要求预处理上界小于素数模数，Lucas 需要能容纳 O(p) 的表。扩展 Lucas 适合各素数幂较小的模数。[Excrt](Math/Excrt.py) 的 `excrt(moduli, residues)` 无解返回 `(-1, -1)`，[ACL Math](../ACL%20by%20shakayami/Math.py) 的 `crt(r, m)` 先传余数，无解返回 `(0, 0)`。
- **整除求和和卷积**　[Floor Sum](Math/Floor%20Sum.py) 顺序为 `(a, b, m, n)`，ACL 为 `(n, m, a, b)`，建议用关键字参数。两边 [NTT](Math/FFT.py) 和 [ACL FFT](../ACL%20by%20shakayami/FFT.py) 都做模卷积。大数组补齐到二次幂的长度必须整除模数减一。[ACL FPS](../ACL%20by%20shakayami/FPS.py) 提供固定模数卷积与形式幂级数运算。
- **回文与几何**　[Manacher](String/Manacher.py) 的 `palindrome_ranges(s)` 逐个产出左闭右开区间，避免复制所有回文串。[凸包](Geometry/ConvexHull.py) 的 `contains_point` 只判严格内部，含边界用 `contains_or_on_boundary`。[通用几何](Geometry/Geometric.py) 的角度用弧度，`Circle.relation` 用 5 表示重合。
- **组合复制**　两个版本的 `Trie`、`FFT`、`Point`、`convex_hull`、`UnionFind`、`floor_sum` 等同名入口会被后粘贴者覆盖。每组选一个版本，或先为需要保留的名字设置别名。
- **[快速输入](Fast%20IO.py)**　将解题逻辑写在 `solve(testcase)` 中，其他模板放在主入口之前。默认 `range(1)` 执行一次，首行给出组数时改用 `range(II())`。组号从 0 开始。导入时绑定 `sys.stdin.buffer.readline`，不读入数据。所有输入统一走这个二进制流，避免混用文本流。
- **按行读取**　`input()` 和 `I()` 读取一行 UTF-8 文本，`LI()` 按空白分词。`II()` 读单个整数，`MI()` 解包一行整数，`LII()` 返回列表。`GMI()` 和 `LGMI()` 分别返回减一后的迭代器和列表。每次调用只读一行，读 n 行整数矩阵用 `[LII() for _ in range(n)]`。
- **长数组**　`LII()` 和 `LGMI()` 遇到换行就停止，下一行可以继续用 `MI()`。块大小按字节计算，结果列表仍需 O(n) 空间。空行和文件末尾都返回空列表。自定义输入可传 `LII(source=stream, chunk_size=65536)`，其中 `stream` 是支持 `readline(size)` 的二进制流。`read_int_array` 是 `LII` 的别名，保留 `zero_based=True`。一行同时含有端点和权值时用 `u, v, w = MI()`，只对端点减一。

## 进阶接口速查

下表按升级清单排列，调用方式以 Python 为准。C++ 的构造参数与类型约束见各头文件的英文注释。新增区间接口采用 0 基左闭右开 `[l,r)`，原有函数保留旧编号。

| No. | Python | C++17 | Usage |
|---|---|---|---|
| 1 | [HLD](Graph/HLD.py) · [TreeDecompose](Graph/TreeDecompose.py) | [hld](../C%2B%2B%20Template/Graph/hld.hpp) | `jump(u,k)` 跳祖先，`kth_on_path(u,v,k)` 从 u 起算。`rooted_parent`、`rooted_size`、`rooted_lca` 首参为临时根，无需重建。`apply_path(u,v,visit)` 依次调用 `visit(l,r,reversed)`，直接使用 0 基半开区间，可接 ACL 线段树。 |
| 2 | [SegTree](../ACL%20by%20shakayami/SegTree.py) · [LazySeg](../ACL%20by%20shakayami/LazySeg.py) | [segment_tree](../C%2B%2B%20Template/Data%20Structures/segment_tree.hpp) | `compact=True` 只存 2n 个聚合值，懒版本另存 n 个标记。`bounds=True` 让懒映射接收 `(tag,value,l,r)`。`find_first`、`find_last` 接受区间与命中条件，无解返回 -1。 |
| 3 | [PositionXorBasis](Data%20Structures/Linear%20Base.py) | [xor_basis](../C%2B%2B%20Template/Data%20Structures/xor_basis.hpp) | `range_can_make(a,queries)` 接受 `(l,r,x)`，以一份基扫描，B 位数耗时 O((n+q)B)。也可 `copy()` 保存前缀快照，`can_make(x,l)` 按下标筛选。根路径按深度插入，`u_basis.path(v_basis,lca_depth)` 得路径上的基。 |
| 4 | [ACAutomaton](String/AC%20Automation.py) | [aho_corasick](../C%2B%2B%20Template/String/aho_corasick.hpp) | 用 `insert_string(pattern,pattern_id,weight)` 注册全部模式，随后可查 `next`、`link`、`is_terminal`、`state_weight`、`bfs_order` 和 `fail_tree`。建好后 `match_weight(text)` 仅扫描文本，每次重复插入都会贡献权值。 |
| 5 | [Factorial](Math/Factorial.py) · [ModInt](Math/ModInt.py) | [combinatorics](../C%2B%2B%20Template/Math/combinatorics.hpp) · [modint](../C%2B%2B%20Template/Math/modint.hpp) | `Factorial(mod=p)` 的组合、排列和卡特兰数查询自动扩表，直接读数组前用 `ensure(n)`，要求 n 小于素数 p。`Mint=ModInt(p)` 返回可复用的类，`Mint(x)` 支持四则运算、幂和 `inv()`，除数必须可逆。 |
| 6 | [NTT](Math/FFT.py) · [ACL FFT](../ACL%20by%20shakayami/FFT.py) | [ntt](../C%2B%2B%20Template/Math/ntt.hpp) | `convolution(a,b)` 按输入和补齐长度选策略。构造时可传 `direct_cutoff` 指定短边阈值，`reuse=True` 复用同长度工作区，`release_workspace()` 释放。`supports(z)` 检查变换长度。 |
| 7 | [分组二进制 Trie](Data%20Structures/0-1%20array%20version.py) | [binary_trie](../C%2B%2B%20Template/Data%20Structures/binary_trie.hpp) | `Trie(n,mx,groups=2)` 共享前缀。`insert(x,g)`、`erase(x,g)` 只改第 g 组。`xor_all(mask)` 在 O(1) 内更新所有组的已有键。`kth_xor(x,k,g)` 和 `kth_key(x,k,g)` 分别取异或结果和当前键。组号、排名都从 0 开始。 |
| 8 | [SuffixIndex](String/Suffix%20Array.py) | [suffix_array](../C%2B%2B%20Template/String/suffix_array.hpp) | `SuffixIndex(s)` 保存排名和相邻 LCP，可调用 `prepare_rmq()` 或按需建表。`rank(n)` 为 -1。`lcp`、`compare_substring`、`equal_substring` 预处理后 O(1)，`count_distinct_substrings()` 不计空串，`longest_repeated_substring()` 返回最左最长重复区间。 |
| 9 | [FWHT](DP/SOS%20DP.py) | [sos_dp](../C%2B%2B%20Template/DP/sos_dp.hpp) | `fwht(a,inverse=False,mod=None)` 原地变换。`xor_convolution(a,b,mod)` 返回新列表，要求等长且长度为正的 2 的幂，支持整数精确计算或正奇模数。 |
| 10 | [GomoryHu](Graph/MaxFlow.py) | [max_flow](../C%2B%2B%20Template/Graph/max_flow.hpp) | 每条无向非负容量边调用一次 `add_edge`。`build()` 跑 n−1 次最大流，`query(u,v)` 查询不同点之间的最小割，耗时 O(log n)。流网络可用 `reset_flow()` 保留容量、重置流量。 |
| 11 | [Hungarian](Graph/Hungrian.py) | [bipartite_matching](../C%2B%2B%20Template/Graph/bipartite_matching.hpp) | `hungarian(cost,maximize=False)` 处理完整矩形整数权矩阵，返回总权和每行匹配的列号。行列均从 0 编号，未匹配行填 -1。匹配较小一侧的所有点。原无权匹配仍从 1 编号。 |
| 12 | [BlockRMQ](Data%20Structures/SpraseTree.py) | [sparse_table](../C%2B%2B%20Template/Data%20Structures/sparse_table.hpp) | `BlockRMQ(a,min)` 或 `BlockRMQ(a,max)` 线性建表，`query(l,r)` 查非空半开区间最值，`arg_query(l,r)` 取最左最优下标，均为 O(1)。旧 `SparseTable` 仍为闭区间。 |
| 13 | [FPS](../ACL%20by%20shakayami/FPS.py) | [ntt](../C%2B%2B%20Template/Math/ntt.hpp) | 固定模数 998244353。`FPS(reuse=True)` 复用 NTT 缓冲。支持求导、积分、求逆、形式对数、指数、幂、开方、带余除法、多点求值和插值。 |
| 14 | [ImplicitTreap](Data%20Structures/Implicit%20Treap.py) | [implicit_treap](../C%2B%2B%20Template/Data%20Structures/implicit_treap.hpp) | `ImplicitTreap(a,op=op,e=e)` 自定义结合运算和单位元，`prod`、`reverse_prod` 查正反序聚合。区间更新另传 `mapping(tag,value,length)` 和 `composition(new,old)`，用 `apply(l,r,tag)`。 |
| 15 | [CSR](Graph/CSR.py) | [csr](../C%2B%2B%20Template/Graph/csr.hpp) | 静态图用 `CSR(n,edges,undirected=False)`，带权图用 `CSR.weighted(n,triples)`。`g[u]` 返回只读邻居视图，`out_edges(u)` 枚举邻居与权重，`edge_range(u)` 返回连续数组中的区间。 |

### 调用条件

- **区间搜索与标记**　`find_first/last` 要求整块命中等价于至少一个子块命中，例如最大值达到阈值。单调前缀条件用 `max_right` 或 `min_left`。Treap 的统一标记须与翻转可交换，标记复合均先执行旧操作。
- **卷积限制**　系数按次数递增排列。NTT 长度须为整除模数减一的 2 的幂。长度不合法时，最多 2¹⁸ 对系数可回退到直接乘法。超过此限制时，只有短边不超过阈值才能直接乘，其他情况抛出 `ValueError`。默认阈值在 Templates 中为 32，在 ACL 中为 40，可用 `direct_cutoff` 覆盖。工作区不会复用已返回的列表。
- **形式幂级数**　`trunc(a,n)`、`inv(a,n)`、`log(a,n)`、`exp(a,n)`、`power(a,k,n)`、`sqrt(a,n)` 返回前 n 项。求逆的常数项非零，形式对数和指数的常数项分别为 1 和 0。幂指数 k 非负。开方选较小首项根，无解抛出 `ValueError`。`derivative(a)` 和 `integral(a)` 求导和零常数积分。`divmod(a,b)` 要求非零除式。`multipoint(a,xs)` 允许重复取点，`interpolate(xs,ys)` 要求点在模意义下互异。

## 值得关注的复杂度

| Operation | Time | Notes |
|---|---|---|
| 后缀数组 SA-IS | O(n + U) 或 O(n log n) | 小字母表或已知整数上界 U 时走线性路径。任意可比较序列需要离散化。[ACL 接口与复杂度](https://atcoder.github.io/ac-library/production/document_en/string.html) |
| AC 自动机枚举匹配 | O(n + z) | 建好自动机后，n 是文本长度，z 是实际输出的匹配数。 |
| 树状数组批量建树 | O(n) | 直接传播部分和。单点修改和前缀查询仍为 O(log n)。 |
| [莫比乌斯变换及逆变换](Math/Mobius.py) | O(n log log n) | 按素数逐层传播。欧拉函数整表和互质对计数各为 O(n)。 |
| 凸包判点与直径 | O(log h) 和 O(h) | h 是凸包顶点数。建包 O(n log n)。 |
| Hopcroft–Karp | O((V + E) √V) | 左右两侧合计 V 个点，共 E 条边。 |
| Dinic 与[容量缩放](Graph/Dinic_Optimized.py) | O(V²E) 和 O(VE log(C+1)) | C 为最大整数容量。缩放版没有通用的 O(E log V) 保证。 |

## 新增模板速查

下表沿用最初的补充清单编号，与上面的 15 项升级独立编号。数组区间均为 0 基左闭右开，名次从 0 开始。数位 DP 的上下界都包含在内。

| No. | Template | Usage | Complexity |
|---|---|---|---|
| 5 | [离线区间去重](Offline/Offline%20Distinct.py) | `offline_distinct(a, queries)` 返回每段中不同元素的数量，答案与输入同序。只求去重时优先用它。 | 期望 O((n+q) log(n+2)) |
| 5 | [莫队](Offline/Mo.py) | `mo_queries(n, queries, add, remove, answer)` 沿用单参数回调。省略 `answer` 时，增删函数接收 `(i, total)` 并返回新的累计值。两种形式均支持左端专用回调。`mo_frequency_sums` 自动使用返回值形式。 | 排序 O(q log q)，常用块长下移动 O(n√q + q) 次 |
| 7 | [数位 DP](DP/Digit%20DP.py) | `DigitDP(initial, step, accept, mod=None)` 提供 `count_up_to(high)` 和 `count_range(low, high)`。超长上界传十进制字符串。 | D 位、S 个状态，O(10DS) 次转移 |
| 8 | [单调斜率优化](Data%20Structures/Convex%20Hull%20Trick.py) | `ConvexHullTrick(maximize=False)` 要求查询 x 不递减。求最小值时插入斜率不递增，求最大值时不递减。 | 插入、查询均摊 O(1) |
| 8 | [李超树](Data%20Structures/Li%20Chao%20Tree.py) | `LiChaoTree(xs, maximize=False)` 预先传入所有可能查询的横坐标，之后斜率和查询顺序任意。两种结构都用 `add_line(m, b)` 和 `query(x)`，空集合返回 `None`。 | d 种横坐标，插入、查询 O(log(d+1)) |
| 9 | [带权并查集](Data%20Structures/Weighted%20UnionFind.py) | `WeightedUnionFind(n, mod=None)` 的 `union(x, y, w)` 表示 `potential[y] - potential[x] == w`。已有相容关系也返回 `True`，矛盾返回 `False`。不连通时 `difference(x, y)` 返回 `None`。 | 均摊 O(α(n)) |
| 9 | [可撤销并查集](Data%20Structures/Rollback%20UnionFind.py) | `RollbackUnionFind(n)` 先存 `token = uf.snapshot()`，执行一批 `union(x, y)`，再用 `uf.rollback(token)` 恢复。只使用当前历史分支上的快照。 | 查询、合并 O(log n)，快照 O(1)，撤销 k 次成功合并 O(k) |
| 10 | [可持久化线段树](Data%20Structures/Persistent%20Segment%20Tree.py) | `PersistentSegmentTree(n)` 的版本 0 全零。`add(version, index, delta)` 和 `set(version, index, value)` 返回新版本号。历史区间和用 `range_sum(version, left, right)`。 | 每次读写 O(log n)，更新新增 O(log n) 个节点 |
| 11 | [SOS DP 和子集变换](DP/SOS%20DP.py) | `sos_dp(a)` 求子集和，`superset=True` 求超集和，`inverse=True` 反演。`bitwise_convolution(a, b, op)` 支持 `"or"`、`"and"` 和 `"xor"`。`subset_convolution(a, b)` 只合并不相交子集。 | 数组长度 2^b，前两种 O(b·2^b)，不相交卷积 O(b²·2^b) |
| 12 | [后缀自动机](String/Suffix%20Automaton.py) | `SuffixAutomaton(text)` 支持 `extend(symbol)`、`contains(pattern)`、`occurrences(pattern)`、`count_distinct_substrings()` 和 `longest_common_substring(other)`。 | 期望 O(n) 建立，子串种数 O(1)，匹配期望 O(m) |
| 13 | [隐式 Treap](Data%20Structures/Implicit%20Treap.py) | `ImplicitTreap(a)` 支持 `insert(i, x)`、`pop(i)`、`delete(left, right)`、`reverse(left, right)`、`range_add(left, right, delta)`、`range_sum(left, right)`。 | O(n) 建树，单次操作期望 O(log n)，释放 k 个节点另需 O(k) |
| 14 | [CDQ 三维偏序](Offline/CDQ.py) | `dominance_counts_3d(points)` 按原顺序返回三个坐标分别不大于当前点的点数。同坐标的其他点计入，默认排除自己。要包含自己可传 `include_self=True`。 | O(n log² n) 时间，O(n) 空间 |
| 15 | [点分治](Graph/Centroid%20Decomposition.py) | `CentroidDecomposition(n)` 在非负边权静态树上先 `add_edge(u, v, weight)` 再 `build()`。`mark(u)` 加标记，`query(u)` 求最近距离，`nearest(u)` 同时返回最小编号，空集返回 `None`。 | O(n log n) 建树，标记和查询 O(log n)，整批清空 O(n) |

### 容易用错的地方

- **莫队**　频次回调需满足 `contribution(value, 0) == 0`。例如按值乘以频次平方求和，可以传 `lambda value, count: value * count * count`。若答案是不可变的单个累计值，区间和可写成 `mo_queries(n, queries, lambda i, s: s + a[i], lambda i, s: s - a[i], initial=0)`。空窗口的初始值默认为 0。需要独立快照时保留 `answer()` 和单参数回调。两种形式都从空窗口出发，处理完后清空窗口。
- **数位 DP**　`step(state, digit)` 返回可哈希的新状态，返回 `None` 代表舍弃这条路径。`accept(state)` 决定该数是否计入。跳过前导零，整数 0 单独读入一位 0。按数位和整除 d 计数可用 `DigitDP(0, lambda s, x: (s + x) % d, lambda s: s == 0, mod)`，只计正整数时从 1 开始。
- **主席树**　静态区间第 k 小用 `tree = PersistentSegmentTree.from_prefixes(a)` 后调用 `tree.kth_value(left, right, k)`。直接对两个版本用 `kth` 时，各位置的频次差必须非负。节点和默认存为有符号 64 位整数，可能溢出时用 `PersistentSegmentTree(n, bigints=True)`。
- **后缀自动机**　追加后首次命中非空模式的次数查询需要 O(n) 重建缓存。尽量批量追加后再查次数。空模式出现 n+1 次。
- **点分治**　当前支持增加标记和 `clear()` 整批清空，自定义统计可遍历 `ancestors(u)` 返回的各级重心与原树距离。

对应题型可参考 [ABC174 F](https://atcoder.jp/contests/abc174/tasks/abc174_f) 的区间去重、[CF 86D](https://codeforces.com/problemset/problem/86/D) 的频次贡献、[AtCoder DP S](https://atcoder.jp/contests/dp/tasks/dp_s) 的数位计数和 [AtCoder DP Z](https://atcoder.jp/contests/dp/tasks/dp_z) 的斜率优化。
