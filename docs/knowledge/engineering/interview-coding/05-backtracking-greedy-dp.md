---
title: 面试 Coding 05：回溯、贪心与动态规划
type: concept
status: growing
tags: [Interview, Backtracking, Greedy, Dynamic Programming, C++]
created: 2026-12-05
updated: 2026-12-05
---

# 面试 Coding 05：回溯、贪心与动态规划

## 先区分三种思维

- **回溯**：枚举选择空间；当前选择影响后续，但需要撤销。
- **贪心**：每一步选择局部最优；必须说明为什么局部选择不会损害全局最优。
- **动态规划**：子问题重叠；定义状态并保存结果，避免重复计算。

看到“所有方案”通常先想回溯；看到“最少/最多”不能直接跳到贪心，先找反例；看到“前缀/子序列/容量/步数”且子问题重复，优先检查 DP。

## 1. 回溯：选择、递归、撤销

下面是**含重复元素的子集枚举**核心片段：外层先执行 `std::sort(nums.begin(), nums.end())`，初始化空 `path`、空 `answer`，令 `n` 为元素数，再调用 `dfs(0)`。相同元素在排序后相邻，`i > start` 只跳过同层重复分支；不能在未排序时依靠这个条件正确去重。这里 `answer` 收集路径快照，`path` 是当前路径。

```cpp
void dfs(int start) {
    answer.push_back(path); // 如果当前路径本身是合法答案
    for (int i = start; i < n; ++i) {
        if (i > start && nums[i] == nums[i - 1]) continue;
        path.push_back(nums[i]);
        dfs(i + 1);
        path.pop_back();
    }
}
```

`path` 是当前递归栈上的选择；进入下一层前加入，返回时撤销。排列问题通常用 `used[i]`；组合问题通常用 `start` 防止重复使用之前位置。

典型题：Subsets、Permutations、Combination Sum、Generate Parentheses、Word Search、N-Queens。

**剪枝必须有依据**：排序后发现当前值已经超过目标、剩余元素不可能补足、某个状态已访问，才能安全剪枝。不要把“看起来不会影响答案”的条件写成剪枝。

## 2. 贪心：寻找交换论证或单调推进

典型题：Jump Game、Gas Station、Merge Intervals、Non-overlapping Intervals、Task Scheduler。

以区间选择为例，按结束时间排序，每次选择最早结束且与已选区间兼容的区间。理由是：在所有可选区间中，结束更早的选择不会比结束更晚的选择留下更少的未来空间，这是一种交换论证。

**面试表达**：先说局部选择，再给“如果最优解没有选它，可以用它替换最优解中的第一个选择，答案不变或更好”的理由。

如果无法证明局部选择，改为 DP、搜索或二分答案；“贪心跑过样例”不是证明。

## 3. 动态规划：四步固定流程

1. 定义 `dp` 的含义，必须能用一句话说完。
2. 写出最后一步如何从更小状态转移。
3. 确定初始值和遍历顺序。
4. 判断是否能压缩到一维，并说明压缩后旧值是否仍会被使用。

### 0/1 背包的方向

容量为 `capacity`，物品重量为 `weight`，价值为 `value`。若每个物品最多使用一次，一维 `dp[c]` 必须从大到小更新，避免本轮物品被重复使用：

```cpp
for (int i = 0; i < item_count; ++i) {
    for (int c = capacity; c >= weight[i]; --c) {
        dp[c] = std::max(dp[c], dp[c - weight[i]] + value[i]);
    }
}
```

完全背包通常从小到大更新，因为同一物品允许再次使用。循环方向不是记忆点，而是由“本轮状态能否再次参与转移”决定。

### 常见 DP 形态

| 形态 | 状态例子 | 代表题 |
|---|---|---|
| 线性序列 | 以位置/前缀为状态 | House Robber、Climbing Stairs |
| 子序列 | `i,j` 表示两个前缀 | LCS、Edit Distance |
| 区间 DP | `[l,r]` 的最优值 | Burst Balloons、回文分割 |
| 网格 | 坐标或剩余资源 | Unique Paths、Minimum Path Sum |
| 状态机 | 持有/不持有/冷冻等 | Best Time to Buy and Sell Stock |

## 常见错误

- 没有定义状态就直接写转移方程。
- 把“子数组”写成可跳过元素的“子序列”，或反过来。
- 0/1 背包循环方向错误，答案悄悄重复使用物品。
- 把贪心当成 DP 的优化，却没有证明交换性质。
- 回溯路径复用但忘记撤销，导致兄弟分支互相污染。

## 练习顺序

子集/排列 → 组合求和 → 网格 DP → 打家劫舍/股票状态机 → 0/1 与完全背包 → LCS/Edit Distance → 贪心区间。

## Related

- [二叉树、堆与二分搜索](./04-tree-heap-binary-search.md)
- [图、拓扑排序与并查集](./06-graph-union-find.md)
- [面试解题流程与复盘](./09-interview-method-and-checklist.md)
