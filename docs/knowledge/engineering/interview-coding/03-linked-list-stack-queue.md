---
title: 面试 Coding 03：链表、栈与队列
type: concept
status: growing
tags: [Interview, Linked List, Stack, Queue, Monotonic Stack, C++]
created: 2026-12-05
updated: 2026-12-05
---

# 面试 Coding 03：链表、栈与队列

## 核心直觉

这组题的难点通常不是容器 API，而是**每次修改前后，指针和容器状态都满足什么不变量**。先画节点和箭头，再写代码；不要在脑中同时修改多个 `next`。

## 1. 链表：哨兵和保存后继

### 反转链表

```cpp
ListNode* prev = nullptr;
ListNode* cur = head;
while (cur != nullptr) {
    ListNode* next = cur->next; // 先保存，否则剩余链表丢失
    cur->next = prev;
    prev = cur;
    cur = next;
}
return prev;
```

**不变量**：循环开始时，`prev` 指向已经反转好的前缀，`cur` 指向尚未处理的链表。

### 哨兵节点

删除头节点、按条件删除、合并链表时，用一个不属于真实数据的 `dummy` 节点统一处理头部边界。常见题：Remove Nth Node From End、Merge Two Sorted Lists、Partition List。

### 快慢指针

- 找中点：快指针每次两步，慢指针每次一步。
- 判环：相遇后再从头开始一个指针，可求环入口。
- 倒数第 K 个：先让快指针领先 K 步，再同步前进。

必须先明确 K 的定义：是节点数、边数，还是允许返回空指针。

## 2. 栈：把“最近一次未解决状态”保存下来

### 括号匹配

左括号入栈，右括号必须匹配栈顶；遍历结束时栈必须为空。不要只比较计数，因为 `([)]` 的数量平衡但顺序错误。

### 单调栈

适用于“下一个更大/更小元素”“温度等待天数”“柱状图最大矩形”。栈保存一个仍未找到答案的候选索引，并保持值的单调性。

以 Next Greater Element 为例：当当前值大于栈顶对应值时，当前值就是栈顶元素的答案；持续弹出直到恢复单调，再把当前索引入栈。

**识别信号**：下一个、最近、左边第一个、右边第一个、遇到更大/更小才结算。

## 3. 队列与 BFS

队列保存“已经发现但还没有处理”的状态。树的层序遍历和无权图最短路都可用 BFS；用 `queue`，并在入队时标记访问，避免重复入队。

```cpp
std::queue<int> q;
q.push(start);
seen[start] = true;
while (!q.empty()) {
    const int u = q.front();
    q.pop();
    for (int v : graph[u]) {
        if (!seen[v]) {
            seen[v] = true;
            q.push(v);
        }
    }
}
```

**距离层数**：按当前队列长度处理一层，或把距离随状态一起入队；不要用一个全局计数混淆不同分支的深度。

## 4. 典型问题地图

| 模式 | 代表问题 | 关键状态 |
|---|---|---|
| 指针重连 | 反转链表、合并链表、复制带随机指针 | `prev/cur/next` |
| 快慢指针 | 环、中点、倒数第 K 个 | 两个速度或间距 |
| 栈匹配 | 有效括号、表达式 | 栈顶是最近未闭合项 |
| 单调栈 | 下一个更大元素、最大矩形 | 未结算索引的单调序列 |
| BFS | 层序、最短路、腐烂橘子 | 当前层和访问状态 |
| 设计 | Min Stack、LRU Cache | 约束不变量 + 辅助结构 |

## 常见错误

- 修改 `cur->next` 前没有保存原后继。
- 删除节点后继续访问已经删除的节点。
- BFS 出队时才标记访问，导致同一个节点重复入队。
- 单调栈存值而不是索引，无法计算距离或定位答案。
- 用递归遍历很深的链表，忽略栈溢出风险。

## Related

- [二叉树、堆与二分搜索](./04-tree-heap-binary-search.md)
- [图、拓扑排序与并查集](./06-graph-union-find.md)
- [C++ 实现、并发与面试表达](./08-cpp-implementation-and-concurrency.md)
