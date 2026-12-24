---
title: STL 容器常用方法速查
type: guide
status: seed
tags: [cpp, STL, vector, deque, list, map, unordered_map, priority_queue, API]
created: 2026-12-16
updated: 2026-12-16
source: cppreference 整理；配合《C++ 面试高频问题 Q&A》§三 使用
---

# STL 容器常用方法速查

> 与 [面试高频问题 Q&A](./interview-qa.md) 的 §三（Q20–Q25）配套：那边讲"为什么这么设计"，这篇讲"实际用什么方法"。

## 一句话理解

面试问"这个容器有哪些常用方法"，真正在考四件事：**增、删、查分别走哪条路**（下标 / 迭代器 / 成员函数）、**返回值是什么**、**什么操作会让迭代器失效**、**有没有隐式副作用**（最典型的是 `map::operator[]` 会插入）。

## 一、所有容器共有的接口

| 方法 | 说明 |
|---|---|
| `size()` / `empty()` | 元素个数（返回无符号类型）/ 是否为空 |
| `begin()` / `end()` | 迭代器首尾（`rbegin()`/`rend()` 反向） |
| `insert()` / `emplace()` | 插入；`emplace` 是原地构造，省一次拷贝/移动 |
| `erase()` | 删除；对序列容器返回**下一个**迭代器（C++11） |
| `clear()` | 清空所有元素（不释放 `vector` 的容量） |
| `swap()` | $O(1)$ 交换两个容器内部指针 |
| `operator==` | 逐元素比较（C++20 起支持 `<=>`） |
| `max_size()` | 该容器理论上能容纳的最大元素数 |

例外：**适配器**（`stack`/`queue`/`priority_queue`）没有迭代器；`array`、`forward_list` 的部分接口不同（见下）。

## 二、序列容器

### 2.1 `vector`（默认首选）

| 方法 | 作用 | 备注 |
|---|---|---|
| `push_back(x)` / `emplace_back(args...)` | 末尾追加 | 均摊 $O(1)$；扩容会使全部迭代器失效 |
| `pop_back()` | 删除末尾 | 不返回被删元素 |
| `insert(pos, x)` / `insert(pos, first, last)` | 任意位置插入 | $O(n)$，之后元素全部后移 |
| `erase(pos)` / `erase(first, last)` | 删除区间 | $O(n)$，返回下一个迭代器 |
| `resize(n)` / `resize(n, val)` | 改变元素个数 | 变大会默认构造新元素 |
| `reserve(n)` | 预留容量（**元素数**） | 只影响 `capacity()`，不改 `size()` |
| `capacity()` / `shrink_to_fit()` | 容量 / 请求缩容 | `shrink_to_fit` 非强制 |
| `operator[]` / `at(i)` | 下标访问 | `[]` 不查越界，`at` 越界抛 `out_of_range` |
| `front()` / `back()` | 首/尾元素引用 | 空容器调用是未定义行为 |
| `data()` | 底层连续内存首地址 | 可与 C 接口互操作 |
| `assign(n, val)` / `assign(first, last)` | 重新赋值 | — |
| `clear()` | 清空（保留容量） | 真正释放用 `vector<T>().swap(v)` |

### 2.2 `deque`

两端都能 $O(1)$ 增删：`push_front` / `emplace_front` / `pop_front`、`push_back` / `emplace_back` / `pop_back`、`front()` / `back()`、`operator[]` / `at()`。

其余接口与 `vector` 类似（`insert`/`erase`/`resize`/`clear`），但**中间插入仍是 $O(n)$**。

### 2.3 `list`（双向链表）

| 方法 | 作用 |
|---|---|
| `push_front` / `push_back` / `emplace_front` / `emplace_back` | 两端插入 |
| `pop_front` / `pop_back` | 两端删除 |
| `insert(pos, x)` / `emplace(pos, ...)` | 任意位置插入（需先找到位置，本身 $O(1)$） |
| `erase(pos)` | 删除，返回下一个迭代器 |
| `splice(pos, other, ...)` | **把一个链表的节点直接搬过来**，$O(1)$ 不拷贝元素 |
| `sort()` | 成员函数（归并排序）——链表不能用 `std::sort` |
| `merge(other)` | 合并两个有序链表 |
| `remove(x)` / `remove_if(pred)` | 删除所有等于 x / 满足谓词的元素 |
| `unique()` / `reverse()` | 去重 / 翻转 |
| `front()` / `back()` / `size()` / `empty()` | — |

### 2.4 `forward_list`（单向链表）

只有"在当前节点**之后**操作"的接口：`insert_after`、`emplace_after`、`erase_after`、`splice_after`；`push_front` / `pop_front`、`before_begin()`。**没有 `size()`**（为了省空间），`begin()` 指向第一个元素、`before_begin()` 指向其前哨。

### 2.5 `array`

固定大小、栈上连续：`operator[]`、`at()`、`front()`、`back()`、`data()`、`fill(x)`、`size()`、迭代器。**没有** `push_back` / `insert` / `erase` / `clear`（长度编译期固定）。

## 三、关联容器（`map` / `set`）

| 方法 | 说明 |
|---|---|
| `insert(...)` / `emplace(...)` | 插入；`insert` 返回 `pair<iterator,bool>`，`bool` 表示是否真的插入了 |
| `find(k)` | 查找，返回迭代器 |
| `count(k)` | 个数（对 map/set 是 0 或 1；对 multimap/multiset 可能 > 1） |
| `contains(k)` | **C++20**，`find(k) != end()` 的简写 |
| `lower_bound(k)` / `upper_bound(k)` | 第一个 $\ge k$ / 第一个 $> k$；**有序容器才有** |
| `equal_range(k)` | 一起返回上下界（遍历所有同 key 元素的标准方式，multimap 常用） |
| `erase(k)` / `erase(it)` | 按 key 或按迭代器删除 |
| `clear()` / `size()` / `empty()` | — |
| `key_comp()` | 比较器 |

`map` 独有（`set` 没有 value 可存）：

| 方法 | 行为（重点） |
|---|---|
| `operator[](k)` | **不存在就插入默认值**——查表时最危险的副作用 |
| `at(k)` | 不存在抛 `std::out_of_range`，不插入 |
| `try_emplace(k, args...)` | C++17，key 已存在时**不构造** value |
| `insert_or_assign(k, v)` | C++17，存在则覆盖、不存在则插入 |
| `extract(it)` / `merge(other)` | C++17，节点句柄：$O(1)$ 搬节点、不重新分配 |

`multimap` / `multiset`：允许重复 key；没有 `operator[]`；常用 `equal_range(k)` 拿到同一个 key 的所有元素。

## 四、无序容器（`unordered_map` / `unordered_set`）

API 与有序版基本一致（`insert`/`emplace`/`find`/`count`/`erase`/`operator[]`/`at`/`try_emplace`/`contains`），**多出**一组与哈希表实现相关的：

| 方法 | 作用 |
|---|---|
| `reserve(n)` | 预留能容纳 n 个元素的桶数（先把桶撑开，避免反复 rehash） |
| `rehash(n)` | 直接设置桶数 |
| `load_factor()` / `max_load_factor(x)` | 当前装载因子 / 设置阈值（超过就 rehash） |
| `bucket_count()` / `bucket_size(i)` | 桶数 / 第 i 个桶里有多少元素 |
| `hash_function()` / `key_eq()` | 当前使用的哈希函数 / 相等判断 |

**没有** `lower_bound` / `upper_bound`（无序）。

> 迭代器失效规则：`rehash` 会使**所有迭代器**失效，但**元素指针/引用仍然有效**；不触发 rehash 的插入不失效。

## 五、容器适配器

| 容器 | 方法 |
|---|---|
| `stack` | `push` / `emplace`、`pop`、`top`、`size`、`empty` |
| `queue` | `push` / `emplace`、`pop`、`front`、`back`、`size`、`empty` |
| `priority_queue` | `push` / `emplace`、`pop`、`top`、`size`、`empty` |

三点提醒：

- 都没有**迭代器**（不支持范围遍历），也没有 `clear()`（要清空可 `p = decltype(p)();`）
- `priority_queue` 默认 `less` 比较 → **大顶堆**；要小顶堆用 `priority_queue<T, vector<T>, greater<T>>`
- `stack`/`queue` 默认底层容器是 `deque`，`priority_queue` 默认是 `vector`

## 六、`string` 顺带

`size` / `length`、`empty`、`operator[]` / `at`、`front` / `back`、`find` / `rfind` / `find_first_of`、`substr(pos, len)`、`compare`、`append` / `operator+=`、`insert` / `erase`、`c_str()` / `data()`、`reserve` / `capacity`。

面试常见：`find` 找不到返回 `std::string::npos`（一个很大的无符号数，**不能和 `-1` 混用比较**）。

## 七、面试爱考的"方法组合"

```cpp
// 1) erase-remove 惯用法（C++20 有 std::erase / std::erase_if）
v.erase(std::remove(v.begin(), v.end(), x), v.end());

// 2) 边遍历边删（erase 返回下一个迭代器）
for (auto it = m.begin(); it != m.end(); ) {
    if (cond(it)) it = m.erase(it);
    else ++it;
}

// 3) 避免 map::operator[] 的插入副作用
auto it = m.find(k);
if (it != m.end()) use(it->second);

// 4) unordered_map 预分配，避免反复 rehash
umap.reserve(10000);

// 5) 带提示的插入：hint 正确时均摊 O(1)
m.insert(hint_it, {k, v});
```

## 八、高频陷阱清单

1. **`operator[]` 会插入**：`m[k]` 在 key 不存在时默认构造并插入——查表请用 `find` / `at` / `contains`。
2. **`erase` 使迭代器失效**，但 C++11 起它返回下一个迭代器，所以 `it = m.erase(it)` 是标准写法。
3. **`size()` 返回无符号数**：`if (v.size() - 1 >= 0)` 永远为真（`-1` 变成巨大正数）。
4. **`vector<bool>` 特化**：按位压缩，`operator[]` 返回 proxy，**不能取地址**。
5. **`reserve` 语义不同**：`vector::reserve(n)` 是 n 个元素；`unordered_map::reserve(n)` 是为 n 个元素预留桶数。
6. **`priority_queue` 默认大顶堆**（与"直觉"反）。
7. **`list` 不能用 `std::sort`**：`std::sort` 要求随机访问迭代器，要用成员函数 `list::sort()`。
8. **`clear()` 不释放容量**：`vector` 要释放用 `vector<T>().swap(v)` 或 `shrink_to_fit()`。
9. **`unordered_map` 迭代顺序不稳定**：不要假设插入顺序；需有序请用 `map`。
10. **`array` 没有 `insert`/`erase`/`clear`**；`forward_list` 没有 `size()`。

## Related

- [面试高频问题 Q&A](./interview-qa.md) — §三 Q20–Q25（vector 扩容、deque vs vector、map vs unordered_map、哈希最坏、list、释放内存）
- [C++ 内存顺序专题总览](./index.md) — 同目录另一条主线
- [06 虚函数与虚函数表](./06-virtual-functions-and-vtable.md) — 对象模型相关

## References

- cppreference：`std::vector` / `std::deque` / `std::list` / `std::map` / `std::unordered_map` / `std::priority_queue` 条目
- ISO C++ 标准 `[container.requirements]`
