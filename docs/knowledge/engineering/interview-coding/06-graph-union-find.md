---
title: 面试 Coding 06：图、拓扑排序与并查集
type: concept
status: growing
tags: [Interview, Graph, BFS, DFS, Topological Sort, Union Find, C++]
created: 2026-12-05
updated: 2026-12-05
---

# 面试 Coding 06：图、拓扑排序与并查集

## 先把题面翻译成图

- 对象是节点，关系是边。
- 关系有方向吗？有权吗？
- 是要连通性、路径、最短距离、环，还是依赖顺序？
- 图是显式输入，还是藏在网格、课程依赖、单词变换、社交关系里？

## 1. DFS/BFS：访问状态比遍历代码更重要

无向图通常用 `visited` 防止重复；有向图判断环时区分三种状态：未访问、当前递归路径、已完成。遇到当前路径中的节点才是回边。

```cpp
void dfs(int u) {
    state[u] = 1; // visiting
    for (int v : graph[u]) {
        if (state[v] == 1) has_cycle = true;
        else if (state[v] == 0) dfs(v);
    }
    state[u] = 2; // done
}
```

网格题先决定邻居方向、边界检查和“什么时候标记已访问”。岛屿数量通常在进入陆地时立刻标记并 DFS/BFS 淹没整块。

## 2. BFS：无权图最短路

BFS 按距离层扩展。第一次访问某节点时，得到的就是从起点到它的最短边数，前提是每条边代价相同。

如果边权只有 0/1，考虑 0-1 BFS；一般非负权使用 Dijkstra；有负权则不能直接使用普通 Dijkstra。

## 3. 拓扑排序：依赖关系的可执行顺序

Kahn 算法维护入度为 0 的节点队列：取出一个节点，删除它发出的边，新的入度 0 节点入队。最后处理节点数少于总数，说明存在环。

代表题：Course Schedule、Course Schedule II、Alien Dictionary。

**不变量**：队列中的节点当前没有未完成前置依赖；已经取出的节点构成合法前缀。

## 4. 并查集：动态维护连通分量

每个元素指向父节点；`find` 找根并做路径压缩，`union` 按大小或秩合并。均摊复杂度接近常数，严格写作 $O(\alpha(n))$，其中 $n$ 是元素个数，$\alpha$ 是反阿克曼函数。

```cpp
int find(int x) {
    return parent[x] == x ? x : parent[x] = find(parent[x]);
}
void unite(int a, int b) {
    a = find(a); b = find(b);
    if (a == b) return;
    if (size[a] < size[b]) std::swap(a, b);
    parent[b] = a;
    size[a] += size[b];
}
```

代表题：Number of Provinces、Redundant Connection、Accounts Merge、Kruskal 最小生成树。

**不适用**：需要删除边、输出具体路径、处理方向或维护复杂边权时，并查集通常不够。

## 5. 最短路选择表

| 条件 | 方法 |
|---|---|
| 无权图 | BFS |
| 边权非负 | Dijkstra |
| 边权为 0/1 | 0-1 BFS |
| 允许负权 | Bellman-Ford 等 |
| 多源无权距离 | 多源 BFS |
| 所有点对距离规模小 | Floyd-Warshall |

## 常见错误

- 把有向图的“已访问”当成无向图逻辑，漏掉当前路径状态。
- BFS 出队时才标记，导致重复入队和距离错误。
- 拓扑排序只处理了部分节点，却仍返回成功。
- 并查集忘记对 `find` 的结果合并，或把连通性问题误用成路径问题。
- 网格下标越界、重复访问、起点和终点规则未澄清。

## Related

- [链表、栈与队列](./03-linked-list-stack-queue.md)
- [回溯、贪心与动态规划](./05-backtracking-greedy-dp.md)
- [分布式系统基础总览](../../distributed-systems/)
