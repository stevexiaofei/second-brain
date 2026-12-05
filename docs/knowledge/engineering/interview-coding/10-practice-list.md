---
title: 面试 Coding 10：分主题练习清单
type: guide
status: growing
tags: [Interview, Coding, Practice, LeetCode, C++]
created: 2026-12-05
updated: 2026-12-05
---

# 面试 Coding 10：分主题练习清单

## 使用说明

这是一份**按模式训练的最小清单**，不是需要一次刷完的题库。题名采用公开平台常见英文名，便于检索；平台题号可能变化，优先用题名和模式定位。

- **P0**：基础通关前必须能独立完成。
- **P1**：完成 P0 后练习变体和综合题。
- **P2**：目标岗位相关或时间充足时再做。
- 第一次做题先限时，不看答案；结束后按 [解题流程与复盘清单](./09-interview-method-and-checklist.md) 记录识别信号和错误。
- “完成”不等于看懂：至少要能解释不变量、复杂度和两个边界样例，并在第二天无提示写出核心逻辑。

## P0：基础高频模式

### 数组、哈希、前缀和

| 题目 | 训练目标 |
|---|---|
| Two Sum | 补数查表、避免使用当前元素两次 |
| Contains Duplicate | 集合与频次的选择 |
| Valid Anagram | 计数数组/哈希 |
| Group Anagrams | 规范化 key |
| Product of Array Except Self | 前后缀、额外空间边界 |
| Subarray Sum Equals K | 前缀和 + 频次哈希，处理负数 |
| Longest Consecutive Sequence | 不排序时的集合起点 |

### 双指针与滑动窗口

| 题目 | 训练目标 |
|---|---|
| Valid Palindrome | 两端跳过无效字符 |
| Two Sum II | 有序数组对撞指针 |
| 3Sum | 排序、去重和不变量 |
| Container With Most Water | 移动短边的证明 |
| Best Time to Buy and Sell Stock | 单次扫描维护历史最小值 |
| Longest Substring Without Repeating Characters | 窗口计数/最后位置 |
| Minimum Window Substring | 满足后收缩的窗口状态 |
| Permutation in String | 固定长度窗口与计数差 |

### 链表、栈、队列

| 题目 | 训练目标 |
|---|---|
| Reverse Linked List | `prev/cur/next` 指针不变量 |
| Merge Two Sorted Lists | 哨兵节点与尾指针 |
| Linked List Cycle | 快慢指针 |
| Remove Nth Node From End | 固定双指针间距 |
| Valid Parentheses | 栈顶匹配最近未闭合符号 |
| Min Stack | 主栈 + 辅助最小值 |
| Evaluate Reverse Polish Notation | 栈与运算顺序 |
| Daily Temperatures | 单调栈存索引 |

### 树、堆、二分

| 题目 | 训练目标 |
|---|---|
| Maximum Depth of Binary Tree | 递归返回值 |
| Binary Tree Level Order Traversal | 分层 BFS |
| Validate Binary Search Tree | 全局边界而非只看父节点 |
| Lowest Common Ancestor | 后序状态合并 |
| Diameter of Binary Tree | 返回高度，同时更新路径答案 |
| Kth Smallest Element in a BST | 中序有序性 |
| Kth Largest Element in an Array | 大小为 K 的小根堆 |
| Binary Search | 半开区间边界 |
| Search in Rotated Sorted Array | 判断哪一半有序 |
| Find Minimum in Rotated Sorted Array | 单调边界 |

### 回溯、贪心、动态规划

| 题目 | 训练目标 |
|---|---|
| Subsets | 每个位置选/不选 |
| Permutations | `used` 状态与撤销 |
| Combination Sum | 可重复选择与剪枝 |
| Word Search | 网格路径访问与撤销 |
| Jump Game | 可达最远位置的贪心证明 |
| Merge Intervals | 排序后合并 |
| Maximum Subarray | 线性 DP / 局部最优 |
| House Robber | 相邻选择约束 |
| Coin Change | 完全背包、不可达状态 |
| Longest Increasing Subsequence | 一维 DP 与二分进阶 |
| Longest Common Subsequence | 二维前缀状态 |
| Word Break | 前缀可分割状态 |

## P1：综合与岗位加深

### 图与并查集

- Number of Islands：网格 DFS/BFS 和访问标记。
- Clone Graph：图复制与引用关系。
- Rotting Oranges：多源 BFS 和分钟层数。
- Course Schedule：有向环与拓扑排序。
- Course Schedule II：输出合法拓扑序。
- Pacific Atlantic Water Flow：反向可达性。
- Word Ladder：隐式图 BFS。
- Redundant Connection：并查集找成环边。
- Accounts Merge：连通分量和映射。
- Network Delay Time：Dijkstra 和过期堆节点。

### 区间、位运算、设计题

- Meeting Rooms II：端点事件或最小堆。
- Non-overlapping Intervals：结束时间贪心。
- Insert Interval：有序区间合并。
- Single Number：异或不变量和适用前提。
- Counting Bits：低位递推。
- Missing Number：异或或求和溢出边界。
- LRU Cache：哈希 + 双向链表，查询与更新平均 $O(1)$；说明哈希平均复杂度的前提。
- Time Based Key-Value Store：版本序列 + 二分。
- Design Twitter：堆、时间戳和多路合并。

## P2：面向 C++/基础设施岗位

这些题不应替代 P0 算法基础，但能检验工程实现能力：

- 实现线程安全队列：互斥锁、条件变量、退出协议。
- 实现固定容量环形队列：读写索引、满/空判定、内存顺序。
- 实现对象池或内存池：对齐、生命周期、异常安全。
- 实现 LRU Cache：所有权和迭代器有效性。
- 实现读写锁或限流器：先说明公平性和进程边界。
- 实现文件分块与副本修复的简化模型：可参考 [Mini CephFS 教学工程](../../distributed-systems/distributed-storage/cephfs-cpp-demo.md)。
- 解释 `vector` 扩容、`unordered_map` rehash、移动语义、虚析构和 RAII。
- 分析数据竞争、`atomic` 与锁的差异：参考 [C++ 内存顺序专题](../cpp/)。

## 四周建议节奏

| 周次 | 重点 | 验收 |
|---|---|---|
| 第 1 周 | 数组、哈希、双指针、滑窗、链表 | 8–10 道 P0；每道能说不变量 |
| 第 2 周 | 栈队列、树、堆、二分 | 8–10 道 P0；能手写边界模板 |
| 第 3 周 | 回溯、贪心、DP、图 | 8–10 道 P0/P1；能定义状态/证明选择 |
| 第 4 周 | 混合模拟、C++ 设计与错题 | 6–8 道交错题；完成 2 次限时模拟 |

每天的最小闭环：1 道新题 + 1 道隔天重做 + 5 分钟复盘。时间不足时，减少新题数量，不要删除复盘。

## 练习记录模板

```markdown
### 日期 / 题目
- 模式：
- 约束：
- 识别信号：
- 朴素方案与瓶颈：
- 最终不变量/状态：
- 时间 / 空间复杂度：
- 边界测试：
- 我的错误：
- 下次重做日期：
```

## 参考与边界

这份清单参考公开经典面试题单的常见主题组织，**不代表公司频率统计，也不保证任何具体面试出现**。题目版权和平台状态以原平台为准；这里保存的是个人学习路线、模式和复盘方法，而不是复制题面或官方题解。

- [LeetCode Top Interview 150](https://leetcode.com/studyplan/top-interview-150/)
- [LeetCode 75](https://leetcode.com/studyplan/leetcode-75/)
- [NeetCode Roadmap](https://neetcode.io/roadmap)
