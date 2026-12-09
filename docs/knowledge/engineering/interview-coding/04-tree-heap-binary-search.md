---
title: 面试 Coding 04：二叉树、堆与二分搜索
type: concept
status: growing
tags: [Interview, Binary Tree, Heap, Binary Search, C++]
created: 2026-12-05
updated: 2026-12-05
---

# 面试 Coding 04：二叉树、堆与二分搜索

## 1. 二叉树：先定义递归返回值

树题写递归前先回答：**这个函数向父节点返回什么信息？** 是高度、是否找到、子树答案，还是从当前节点出发的最优值？返回值定义不清，代码容易变成多个全局变量互相修改。

### 三种遍历

- 前序：处理当前节点，再处理左右子树；适合序列化、路径构造。
- 中序：左、当前、右；二叉搜索树中得到有序序列。
- 后序：先拿到左右子树结果，再处理当前；适合高度、直径、平衡性。

### 高频递归模式

```cpp
int height(TreeNode* node) {
    if (node == nullptr) return 0;
    return 1 + std::max(height(node->left), height(node->right));
}
```

典型题：Maximum Depth、Diameter of Binary Tree、Validate BST、Lowest Common Ancestor、Binary Tree Level Order Traversal、Serialize and Deserialize Binary Tree。

**BST 边界**：验证二叉搜索树时，不要只和父节点比较；要维护整个允许区间，且先明确重复值放左边、右边还是不允许。

## 2. 堆：只保留当前最有价值的 K 个

`priority_queue` 适用于动态维护最大/最小候选。

- 求前 K 大：用大小为 K 的小根堆，堆顶是当前前 K 大中的最小者。
- 求前 K 小：用大小为 K 的大根堆。
- 合并 K 个有序链表：堆中保存每个链表当前头节点。
- 数据流中位数：一个大根堆保存较小半部，一个小根堆保存较大半部。

**不变量**：堆大小受控；当新候选比堆顶更有价值时替换堆顶。复杂度通常为 $O(n\log k)$，其中 $n$ 是元素数，$k$ 是保留的候选数量。

## 3. 二分搜索：二分答案，不只二分数组

二分的本质是存在一个单调谓词：某个边界左侧为假，右侧为真，或者反过来。先写谓词，再选区间口径。

### `[left, right)` 模板

```cpp
int left = 0;
int right = static_cast<int>(nums.size());
while (left < right) {
    const int mid = left + (right - left) / 2;
    if (predicate(nums[mid])) right = mid;
    else left = mid + 1;
}
return left;
```

这里假设数组长度能用 `int` 表示，`predicate` 的结果随下标从左到右由假变真，返回第一个为真的下标；若全为假，返回 `nums.size()`，不能直接解引用。`left` 左边已排除为假，`right` 及其右边已确认为真或是尾后位置。若谓词反向单调，需要相应修改，不能机械套用。

例如有序数组 `[1, 2, 2, 4]`，谓词为“值至少是 2”时返回 1；目标改为 5 则返回 4（尾后位置），空数组返回 0。答案二分时通常判断的是候选答案 `mid` 的可行性，而不是 `nums[mid]`。

### 三类二分

1. 有序数组查找：Search in Rotated Sorted Array、Find First and Last Position。
2. 边界查找：第一个满足条件的位置、`lower_bound` / `upper_bound`。
3. 答案二分：猜一个答案，判断是否可行；如最小速度、最小容量、最大最小值。

**识别信号**：最小的最大值、最大的最小值、在某个能力下是否可行、可行性随答案单调变化。

## 常见错误

- `mid = (left + right) / 2` 可能溢出；用 `left + (right-left)/2`。
- 循环区间混用闭区间和半开区间。
- 答案谓词其实不单调，却强行二分。
- 树递归没有定义空节点返回值，或重复计算子树导致指数复杂度。
- `priority_queue` 默认是大根堆，比较器方向写反。

## 练习顺序

树的遍历 → BST 验证/LCA → 层序 BFS → 堆 Top K → 标准边界二分 → 答案二分。

## Related

- [链表、栈与队列](./03-linked-list-stack-queue.md)
- [回溯、贪心与动态规划](./05-backtracking-greedy-dp.md)
- [面试解题流程与复盘](./09-interview-method-and-checklist.md)
