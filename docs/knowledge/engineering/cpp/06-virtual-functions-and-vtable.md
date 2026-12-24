---
title: 虚函数与虚函数表：为什么需要、怎么实现、代价是什么
type: concept
status: seed
tags: [cpp, virtual-function, vtable, vptr, polymorphism, object-model, abi]
created: 2026-12-15
updated: 2026-12-15
source: 通用 C++ 对象模型知识整理（Itanium ABI / MSVC 实现约定）；由《C++ 面试高频问题 Q&A》Q3 展开
---

# 虚函数与虚函数表

> 前置：无。这不是内存顺序专题的一部分，只是同在一个 `cpp/` 目录下的语言机制笔记。

## 一句话理解

**C++ 默认把"调哪个函数"在编译期就定死；虚函数把它推迟到运行期，按对象的真实类型决定。** 实现手段只有两样东西：每类一张**虚表（vtable）**，每个对象一个**虚表指针（vptr）**——代价是一次间接跳转和一个指针的空间。

## 一、为什么需要虚函数

### 1.1 没有虚函数时会怎样

C++ 默认是**静态绑定**：`p->f()` 调用谁，编译期按 `p` 的**静态类型**决定。

```cpp
struct Shape { double area() const { return 0; } };
struct Circle : Shape {
    double r = 1;
    double area() const { return 3.14 * r * r; }
};

void print(Shape& s) { std::cout << s.area(); }   // 永远打印 0

Circle c;
print(c);   // 实参是 Circle，但 s 的静态类型是 Shape → 调 Shape::area
```

编译器只看到 `s` 的静态类型是 `Shape`，它不知道也不会去猜实参是什么类型。

### 1.2 传统解法：类型标签 + switch

```cpp
enum Kind { Circle, Rect };

double area(const Shape& s) {
    switch (s.kind) {          // 每加一种形状，所有 switch 都要加分支
        case Circle: ...
        case Rect:   ...
    }
}
```

问题在于：**调用点必须知道所有类型**。每新增一个派生类，所有分派点都得改，容易漏，而且调用方依赖了实现细节——违反开闭原则。

### 1.3 虚函数把分派交给对象

```cpp
struct Shape {
    virtual double area() const { return 0; }
    virtual ~Shape() = default;   // 见 §4.1
};
struct Circle : Shape {
    double area() const override { return 3.14 * r * r; }
};

void print(Shape& s) { std::cout << s.area(); }   // 运行期按真实类型分派
```

现在调用方只写一次 `s.area()`，**对象自己带着"该调哪个实现"的信息**。新增派生类无需改调用方——这就是「对扩展开放、对修改关闭」在语言机制上的落点。

术语上这叫**运行时多态（dynamic dispatch）**；与之相对的是**静态多态**：模板、函数重载、CRTP（见 §3.3）。

## 二、它是怎么实现的

### 2.1 两个东西

| 东西 | 粒度 | 何时确定 | 存放 |
|---|---|---|---|
| `vtable`（虚表） | **每个类一张** | 编译期（静态数据，通常在只读段） | 不属于任何对象 |
| `vptr`（虚表指针） | **每个对象一个** | 构造函数执行时由编译器写入 | 对象内存开头附近（Itanium ABI 下通常是偏移 0） |

### 2.2 内存布局长什么样

```text
        Derived 对象                      vtable(Derived)
   ┌──────────────────┐            ┌──────────────────────────┐
   │ vptr ────────────────────────► │ [0] Derived::f()  ← 覆盖 │
   ├──────────────────┤            ├──────────────────────────┤
   │ 成员数据 ...      │            │ [1] Base::g()     ← 继承 │
   └──────────────────┘            ├──────────────────────────┤
                                   │ [2] Derived::extra()     │
                                   └──────────────────────────┘

        Base 对象                         vtable(Base)
   ┌──────────────────┐            ┌──────────────────────────┐
   │ vptr ────────────────────────► │ [0] Base::f()            │
   ├──────────────────┤            ├──────────────────────────┤
   │ 成员数据 ...      │            │ [1] Base::g()            │
   └──────────────────┘            └──────────────────────────┘
```

**同一槽位 0，两张表里放的是不同函数**。这就是运行时多态的全部秘密。

### 2.3 派生类虚表怎么造

规则只有三条，顺序很重要：

1. **先照抄**基类虚表的全部槽位（保持位置不动）
2. **覆盖**被 override 的槽位（换成派生类的函数地址）
3. **追加**派生类新增的虚函数

槽位编号在继承链上因此是**固定的**：编译出来的调用代码永远是"取第 0 号槽"，而不需要知道 `p` 指向什么。**是谁填进去的，由对象的 `vptr` 决定。**

### 2.4 一次虚调用的流程

```mermaid
flowchart LR
    A["p->f()"] --> B["取出 p 里的 vptr"]
    B --> C["vtable + 固定槽位偏移"]
    C --> D["取出函数指针"]
    D --> E["间接调用，this = p"]

    classDef step     fill:#eef2ff,stroke:#c7d2fe,color:#312e81,stroke-width:1.5px
    classDef action   fill:#fff7ed,stroke:#fdba74,color:#7c2d12,stroke-width:1.5px
    classDef decide   fill:#fef3c7,stroke:#fcd34d,color:#78350f,stroke-width:1.5px
    classDef branchNo fill:#f0fdf4,stroke:#86efac,color:#166534,stroke-width:1.5px
    classDef branchYes fill:#eef2ff,stroke:#c7d2fe,color:#3730a3,stroke-width:1.5px

    class A,E step
    class B,C,D action
```

这跟 C 里手写"函数指针表"在思路上是一回事，区别是**编译器自动填表、并保证继承链上槽位一致**。

### 2.5 多重继承时为什么会变复杂

一个类继承两个带虚函数的基类时，对象里会有**两个 `vptr`**（每个基类子对象一个），把 `Derived*` 转成第二个基类的指针时，地址需要调整（加一个偏移）——这种"调整后的调用入口"通常叫 **thunk**。这是多继承"复杂、别滥用"的真正技术来源，不是语法上的别扭。

## 三、代价：为什么不是所有函数都写成 virtual

### 3.1 有形成本

| 代价 | 说明 |
|---|---|
| 对象变大 | 64 位下一个 `vptr` = 8 字节（空类原本 1 字节，加虚函数就变成 8） |
| 调用变慢 | 一次**间接跳转**，且**通常不能内联**——热路径上失去内联是主要损失 |
| 分支预测 | 多态调用点密集时，间接跳转容易预测失败 |
| 每类一张表 | 类多则只读数据多（通常可忽略） |

### 3.2 能拿回多少：去虚化

- `final`（类或函数）→ 编译器知道没有进一步覆盖，可直接绑定
- 编译器能证明动态类型（栈上对象、`Base b; b.f();`）→ 同样直接绑定
- 传值而非引用/指针 → 根本不存在多态（见 §4.4 对象切片）

### 3.3 三种"多态"怎么选

| 方式 | 分派时机 | 开销 | 什么时候用 |
|---|---|---|---|
| 虚函数 | 运行期 | vptr + 间接跳转，难内联 | 类型集合**开放**、需要运行期决定 |
| CRTP（静态多态） | 编译期 | 零开销，可内联 | 类型**编译期已知**，追求极致性能 |
| `std::variant` + `visit` / 枚举 + switch | 运行期 | 无虚表，但每个 `visit` 是编译期展开的分支 | 类型集合**封闭**、数量少 |

## 四、六个必须知道的坑

### 4.1 基类析构函数必须是虚的

```cpp
Base* p = new Derived();
delete p;   // 基类析构非虚 → 只调 ~Base()，派生部分泄漏，标准里是 UB
```

虚析构的实质是：**给虚表加一个析构槽**，让 `delete` 也能按动态类型选析构函数。

### 4.2 构造/析构期间调用虚函数不呈现多态

构造时先构造基类：此刻 `vptr` 还指向**基类**虚表，等进入派生构造才换成派生表。所以：

- 基类构造函数里调用的虚函数，调到的是**基类版本**
- 析构方向相反（派生析构完，`vptr` 已经退回基类表）

这不是"实现偷懒"，而是正确性要求：基类构造时派生成员还没初始化，不能调派生实现。

### 4.3 默认参数是静态绑定的

```cpp
struct Base { virtual void f(int x = 1); };
struct D : Base { void f(int x = 2) override; };
Base* p = new D;
p->f();   // 调到 D::f，但 x 取 Base 那份默认值 = 1
```

虚函数只让**函数体**动态，默认参数按静态类型取。少数"虚不生效"的地方。

### 4.4 对象切片

```cpp
void g(Base b);     // 按值传参
g(Derived{});       // 只切走基类子对象，vptr 也变回 Base 的
```

多态立刻失效。传引用或指针，别按值传多态对象。

### 4.5 覆盖写错签名会静默变成"隐藏"

```cpp
struct D : Base {
    void f() const;   // 与基类的 void f() 只差一个 const → 不是覆盖！
};
```

加 `override` 关键字，编译器会报错。这是最省事的防呆。

### 4.6 不要假设虚表的布局

槽位顺序、"析构占几个槽位"、`vptr` 在对象的哪个偏移，都是 **ABI 实现细节**：

- Itanium ABI（GCC / Clang）里虚表前面通常还有 offset-to-top 与 typeinfo 指针，虚析构占 complete/deleting 两个入口
- MSVC 的布局另有规则

**手写假设的代码换编译器就炸**。看汇编学原理可以，别写进生产代码。

## 五、怎么验证

```cpp
struct Empty {};
struct WithVirtual { virtual ~WithVirtual() = default; };

static_assert(sizeof(Empty) == 1);          // 空类占位
// 64 位下通常 sizeof(WithVirtual) == 8 —— 就是一个 vptr
```

看真实生成的代码：`g++ -O2 -S` 或 Compiler Explorer，对比 `p->f()` 在非虚/虚两种情况下是 `call f`（直接）还是 `call *offset(%rax)`（间接）；再给类加 `final` 看是否变回直接调用。

## 六、我的理解

- 虚函数不是"多态的实现"，而是**把分派责任从调用方转移给对象**的设计：调用方只依赖接口，对象携带自己该做什么。这一点比"查表跳转"更本质。
- 它的成本几乎全部来自**间接跳转导致不能内联**，而不是"查表"本身。所以优化虚调用的关键不是把表变小，而是让编译器能看见类型（`final`、局部对象、模板）。
- 判断该不该用虚函数，问一句：**调用点这一行代码，在编译期是否知道对象的真实类型？** 知道就别用。

## Related

- [面试高频问题 Q&A](./interview-qa.md) — Q2（虚析构）、Q3（本节结论）、Q5（对象切片）、Q42（虚函数 / CRTP / `std::function` 开销对比）
- [C++ 内存顺序专题总览](./index.md) — 同在 `cpp/` 的另一条线：并发与内存模型
- [04 无锁实战：自旋锁、SPSC 与 RCU](./04-lock-free-patterns.md) — 另一条线的对照：共享数据的并发正确性
- [PyTorch C++ 核心](../../ai/systems/pytorch/pytorch-cpp-core.md) — 工业级 C++ 代码里虚接口的实际形态

## References

- Itanium C++ ABI（虚表布局与虚析构入口）
- cppreference: `virtual function specifier` / `override` / `final`
- Scott Meyers, *Effective C++*（"绝不在构造和析构过程中调用 virtual 函数"）
- Scott Meyers, *More Effective C++* / *Effective Modern C++*（对象切片、`override`）
