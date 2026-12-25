# \# BiSafeLink（双链 / BSL）

# 

# \*\*一句话：\*\* 一个 Godot 4 的 GDExtension 双向安全链接插件。引用者保存的就是一个普通

# `Node` 成员（零包装、零每帧查表）。它支持两种模式：显式链接（`slink` + `sdel`）和自动链接

# （`alink`，引擎真正销毁节点时自动清理成员，不需要改项目的删除管线）。

# 

# 文档只提供两种语言、两个文件：

# 

# \- 中文：本文件（`README.zh-CN.md`）

# \- 英文：\[`README.md`](README.md)

# 

# 两份文档也会复制进 `addons/bsl/`，随插件文件夹一起分发。

# 没有编辑器设置项，也没有运行时语言切换。

# 

# \---

# 

# \## 1. 这个插件做什么、不做什么

# 

# \- 热路径就是你原来写的那句原生成员访问，例如 `if a != null and a is HP: a.hp -= 10`。

# &#x20; 双链不包装目标，也不在读取时查任何表。

# \- 只追踪两种显式建链：\*\*显式模式\*\*（`slink`）和\*\*自动模式\*\*（`alink`）。单纯赋值不会被拦截。

# \- \*\*显式模式\*\*只有在目标通过 `sdel()` 删除时才同步清空成员；目标走原生 `queue\\\_free()`、

# &#x20; `free()`、场景卸载或节点移出场景树，都会绕过显式契约，插件不会补救。

# \- \*\*自动模式\*\*（`alink`）使用 GDExtension 的 instance binding 销毁回调。引擎真正销毁被链接的

# &#x20; 目标或引用者时，自动链接会自动清理，不需要调用 `sdel()`。它不依赖场景树事件：

# &#x20; `remove\\\_child()` 或换父节点\*\*不会\*\*清空自动链接。

# \- 两种模式都不连接 `tree\\\_exiting` / `tree\\\_exited`，也不做每帧轮询；不用 GC。显式模式不装任何

# &#x20; 销毁钩子；自动模式会给每个参与节点挂一份原生 instance binding。

# \- 不做全局可达性扫描，不加锁，\*\*非线程安全\*\*。

# \- 只保证\*\*直接成员变量\*\*。局部变量、数组、字典和嵌套对象图都不会被遍历。

# \- 当前版本暴露六个函数，不包含基类、别名或 `ulink` 等额外交互接口。

# 

# \---

# 

# \## 2. 对外 API（六个函数）

# 

# 都是原生类 `BSL` 的静态方法：

# 

# ```gdscript

# BSL.slink(owner: Node, target: Node, member\_name: StringName = \&"") -> Node   # 显式

# BSL.alink(owner: Node, target: Node, member\_name: StringName = \&"") -> Node   # 自动

# BSL.sdel(node: Node) -> void

# BSL.is\_slink(node: Node) -> bool   # 显式或自动，任意参与

# BSL.is\_alink(node: Node) -> bool   # 仅自动模式

# BSL.flush\_sdel() -> void

# ```

# 

# 额外暴露这两个查询接口，是因为混合项目需要区分自动链接和显式链接：is\_slink() 是“是否参与任意

# 链接”的通用判断，is\_alink() 只回答自动模式这一更窄的问题。两者都是 O(1)，且无副作用。

# 

# 为什么是 BSL.slink(...) 而不是裸全局函数 slink(...)？

# 

# GDScript 的全局作用域函数是 Godot 引擎内置的 utility 函数，GDExtension 不能注册新的全局函数。

# 在本工作区使用的 godot-cpp（扩展 API 4.5.0）里，ClassDB::bind\_static\_method("@GlobalScope", ...)

# 会直接报 Class '@GlobalScope' doesn't exist.，因为 godot-cpp 只查自己维护的扩展类表。

# 所以原方案里“备选的 BSL 类静态方法”在这里就是主入口：BSL.slink()、BSL.sdel()、

# BSL.flush\_sdel()。不需要任何 GDScript autoload 或脚本垫片。

# 

# 编辑器内置类文档（XML）

# 

# Godot 编辑器内置类参考来自 doc\_classes/BSL.xml，它通过 GodotCPPDocData 编译进

# debug/editor 版 DLL（release 模板不包含文档）。重新编译插件并重启编辑器后，在 Godot 帮助

# （F1）里搜索 BSL，或在脚本里对类名 Ctrl+Click 即可看到文档。

# 

# 该 XML 类文档目前使用中文，和本项目已有的 doc\_classes 保持一致。GDExtension 的类文档每个类

# 只有一份 XML，没有插件级文档语言切换；英文说明由 README.md 提供。如果想让编辑器

# 帮助里显示英文，需要替换 XML 内容并重新编译。如果文档没有出现，先确认用的是重新编译过的

# target=template\_debug 或 editor 版 DLL（不是只有 template\_release），然后重启编辑器。

# 

# slink(owner, target, member\_name = "")

# 

# · 成功时返回 target 本身（原生 Node，不是包装器）。

# · owner 是持有成员变量的节点，target 是被引用的节点。

# · 两参数（member\_name 为空）：扫描模式。 某个 owner 第一次用扫描模式建链时，扫描一次它的

# &#x20; 直接脚本成员（PROPERTY\_USAGE\_SCRIPT\_VARIABLE）并缓存名字；删除时遍历缓存，把当前值仍等于

# &#x20; 目标的成员置空。

# · 三参数（member\_name 非空）：精确模式。 删除时只检查和清空指定成员，每条边 O(1)。

# &#x20; 同一个 (owner, member) 重新链接到新目标时，会替换该成员指向旧目标的登记。

# · 两种模式在置空前都会再次比对当前值。如果 a 已经被重新赋值为新目标，旧目标删除时

# &#x20; 不会误清 a。

# · 当 owner 或 target 为空/无效，或者任意一方已经在删除缓冲里（调用过 sdel）、已经

# &#x20; 被 queue\_free 排队时，返回 null 且不建链。

# · 写法 a = BSL.slink(self, target, "a") 是安全的：slink 先执行、赋值后发生，因此建链时

# &#x20; 不能要求成员当前已经等于 target。

# 

# alink(owner, target, member\_name = "")

# 

# · 参数、返回值和扫描/精确成员规则与 slink() 相同，但建立的是自动链接。

# · 目标被引擎销毁时（queue\_free()、free()、场景卸载等），所有已登记的引用者成员会按同样的

# &#x20; 值校验自动清空；不需要调用 sdel()。

# · 引用者被引擎销毁时，它自己作为引用者的自动出边登记会自动从目标表里摘除。

# · remove\_child() 和换父节点不会清空自动链接；只有对象真正销毁才会。因此自动模式适合 UI

# &#x20; 引用，也适合仍存活的对象池。

# · 目标已经进入删除缓冲或被 queue\_free() 排队时，和 slink() 一样会被拒绝。重复的

# &#x20; (owner, target, member) 自动链接直接返回目标，不会重复登记。

# · 自动模式会给每个参与链接的 owner 和 target 各挂一份 GDExtension instance binding（每个参与

# &#x20; 节点少量额外内存）。不增加节点、不连接场景树信号、不做每帧轮询。

# · 同一个成员允许混用两种模式，但重新链接只会替换同一模式里的显式成员登记。另一模式的旧登记

# &#x20; 可能保留到旧目标销毁；值校验仍会阻止误清新目标。

# · 把它作为底层契约前，请先看第 4 节的“自动模式风险与边界”。

# 

# sdel(node)

# 

# 1\. 清入边：把指向 node 的所有显式与自动已登记引用者成员同步置空（带值校验）。

# 2\. 清出边：把 node 作为引用者，在所有目标表中的显式与自动登记都摘除。

# 3\. 清掉 node 的成员扫描缓存。

# 4\. 把 node 的 ObjectID 放进删除缓冲，并在最外层 sdel() 调用结束时自动把缓冲交给

# &#x20;  queue\_free()。

# 

# sdel(null) 安静返回。对一个合法但没有链接的节点调用 sdel() 也是允许的——它照样会被

# queue\_free() 排队删除（sdel 是安全删除入口，不只是清表函数）。重复 sdel() 会被忽略或

# 无害处理。不需要手动调用 flush\_sdel()；queue\_free() 本身就会把真正释放延迟到本帧末。

# 自动链接不需要 sdel()；它提供的是显式链接和混合项目的统一入口。

# 

# is\_slink(node)

# 

# 当 node 参与任意安全链接时返回 true：作为显式或自动链接的引用者有出边、作为目标有入边，

# 或正处于一次 sdel()/自动清理过程中。节点为空/无效或没有任何登记时返回 false。清理结束后

# 链接已被清除，此处返回 false。这是 O(1) 的表查询，不修改链接，也不会创建节点。

# 

# 显式链接节点自己判断该走哪条删除路径时这样用：

# 

# ```gdscript

# if BSL.is\_slink(self):

# &#x20;   BSL.sdel(self)

# else:

# &#x20;   queue\_free()

# ```

# 

# 自动链接不需要这个分支：直接原生 queue\_free() 即可。显式模式下不要只判断“有没有被指向”：

# 只是作为引用者存在的节点也必须走 sdel，否则它会留下未摘除的出边登记。

# 

# is\_alink(node)

# 

# 当 node 参与自动链接（alink）——作为引用者或目标，或正处于自动销毁清理过程中——时返回

# true；显式链接节点、空/无效节点和未登记节点返回 false。O(1)，无副作用。

# 

# flush\_sdel()

# 

# 可选的兼容入口：把缓冲里仍能通过 ObjectDB 找到的 Node 逐个交给 queue\_free()。

# sdel() 已经会在最外层调用结束时自动刷新，所以通常不需要在脚本里调用它，缓冲为空时调用是

# 安全的空操作。自动链接的销毁清理不走这个缓冲。真正析构仍然发生在当前帧末（引擎的延迟释放点），

# 因为用的是 queue\_free()。因此：

# 

# · 成员置空在 sdel() 时同步完成。

# · 即使 sdel() 已自动刷新，内存释放仍要等引擎的延迟释放。

# · sdel() 刚跑完的那一帧里，is\_instance\_valid(node) 仍可能是 true。

# · 不需要每帧回调，也不需要 GDScript 侧的 flush 循环。

# · 如果在 sdel() 触发的 GDScript setter 里调用 flush\_sdel()，会推迟到当前清表过程及排队中的

# &#x20; 删除全部结束后再执行。

# 

# \---

# 

# 3\. 两参数与三参数对比

# 

# &#x20;两参数（member\_name 为空） 三参数（member\_name 非空）

# 用途 便利：自动清掉所有仍指向目标的直接脚本成员 精确 / 低删除成本

# 建链成本 每个 owner 首次扫描一次 get\_property\_list() 并缓存；之后平均 O(1) 平均 O(1) 的哈希表操作；不扫属性

# 删除成本 O(指向目标的边数 × 该 owner 缓存的成员数) O(指向目标的边数)，每条一次属性 get/set

# 能发现的成员 仅直接 GDScript 脚本变量 恰好指定的成员/属性

# 未标注类型的 var a 支持（NIL 类型的候选也会缓存） 名字写对即可

# C++ 普通成员字段 看不到 需要经 ADD\_PROPERTY 暴露属性，并使用三参数

# 值校验 有，置空前比对 有，置空前比对

# 同一个成员改指向新目标 旧目标上的扫描登记会保留到旧目标被删除；值校验防止误清 旧的 (owner, member) 显式登记被移除并替换

# 

# 两种模式相互独立，同一个 owner 可以同时对同一个目标有扫描登记和显式登记。不做深递归，不检查

# 数组或字典。

# 

# \---

# 

# 4\. 所有权、生命周期与两种契约

# 

# 显式模式：参与双方都必须走 sdel()。 契约由调用方执行，不装任何销毁钩子。

# 

# · 目标先死（显式）： BSL.sdel(target) 清引用者成员、摘掉目标自己的出边，并自动用

# &#x20; queue\_free() 排队删除目标。

# · 引用者先死（显式）： BSL.sdel(owner) 摘掉引用者自己的出边，并清掉指向它的入边。之后

# &#x20; 目标再删除不会崩。

# · 引用者走原生删除（显式）： 反向表只存 ObjectID。之后 sdel(target) 时用

# &#x20; ObjectDB::get\_instance() 校验，失效 owner 的条目直接丢弃，不碰野指针。

# · 目标走原生删除（显式）： 插件收不到通知，所以成员不会被清空，表里的条目也不会自动清理。

# &#x20; 成员会表现成 Godot 正常的“已释放对象引用”，残留的 ObjectID 键不会解析到新对象，只占内存，

# &#x20; 直到后续某次清理或进程退出。

# · 重复 sdel() / 空参数 / 未注册节点： 按上面的规则幂等处理。

# · 重入： 清空成员会调用 Object.set()，可能触发 GDScript setter；setter 里可能再调

# &#x20; slink()、alink()、sdel() 或 flush\_sdel()。遍历前会先做快照；嵌套 sdel() 进入排队；

# &#x20; 嵌套 flush\_sdel() 延后。不会一边遍历活动容器一边让用户代码改它。

# · 属性 setter： 成员如果带自定义 setter，置空会触发它。如果 setter 拒绝 null，可能挡住

# &#x20; 清空；插件不保证能强制写入。

# · owner 换脚本或属性消失： 扫描缓存是首次建链时的脚本成员表；后续脚本变化后需重新建链。

# · 不接树事件： 节点 remove\_child + add\_child（换父节点）并没有销毁，不能把 sdel()

# &#x20; 放进 tree\_exited 之类的地方当“通用清理”；sdel() 是显式删除。

# · 非线程安全： 时序和线程归属由调用方负责。

# 

# 自动模式：不需要 sdel()。 alink() 会给参与链接的 owner 和 target 各挂一份 GDExtension

# instance binding。引擎真正销毁其中任意一个对象时，free 回调会摘除自动登记，并对仍存活的

# 引用者成员做同样的值校验和置空。自动清理只处理自动链接；显式链接仍然遵守上面的显式契约。

# 

# 自动模式风险与边界

# 

# · 清理发生在原生对象销毁回调里。 清空成员会调用 Object.set()，可能在销毁时触发 GDScript

# &#x20; setter。这是风险最高的地方：请在实际 Godot 版本（本工程是 4.8）上测试自定义 setter、引用者和

# &#x20; 目标同帧销毁、整个场景卸载、UI 整体销毁。

# · 引用者和目标同帧销毁时是尽力而为。 已进入自动销毁标记的引用者会被跳过，但子节点回调如果

# &#x20; 先到达一个正在销毁、尚未标记的父节点，setter 可能看到销毁期的状态。不要依赖批量销毁过程中的

# &#x20; 成员清空副作用。

# · 依赖引擎的原生机制。 GDExtension instance binding 在本工程使用的 4.5+ API 中存在，但销毁

# &#x20; 期行为必须在目标引擎版本上实测；本次发布不声称已覆盖移动端或所有销毁顺序。

# · 插件卸载时仍有存活对象。 自动模式会把原生回调留在节点上。如果扩展库在节点仍存活时被卸载，

# &#x20; 之后的 free 回调会指向已卸载的代码。本插件 reloadable = false；不要在插件卸载/关闭过程中

# &#x20; 保留活动自动链接。正常场景销毁发生在扩展关闭之前应当是安全的，但要在宿主项目里验证。

# · 离开场景树不等于销毁。 remove\_child() 和换父节点不会清空自动链接；只有真正的对象销毁

# &#x20; 才会。节点先从树上移除、之后再真正释放时，binding 回调仍然会在释放时执行。

# · 同一成员混用显式与自动模式。 重新链接只替换同一模式里的登记。另一模式的旧登记可能保留到

# &#x20; 旧目标销毁；值校验会阻止误清新目标，但不会自动完成跨模式的全部簿记替换。

# · 每帧零开销，但链接期状态更多。 自动模式会给每个参与节点增加一份原生 instance binding 和

# &#x20; 第二套链接表。公共数组/字典/局部变量仍不受追踪，且非线程安全、不能跨进程使用。

# 

# \---

# 

# 5\. 性能说明与实测记录

# 

# 测试设备硬件、原始日志、实测结果和已知限制见

# docs/performance-test-report.md。下面说明的是成本模型；报告记录的是

# 这台测试机上实际观察到的数据。

# 

# · 成员读写：插件零开销，成员就是原生 Node 引用。

# · 完全没用双链的节点：零开销，没有回调、没有轮询、没有逐节点登记。

# · slink（显式）：平均 O(1) 哈希/向量操作，加上一次很小的 owner 出边去重扫描。owner → 出边

# &#x20; 索引还能避免删除 owner 时全表扫描。

# · slink（扫描模式，每个 owner 首次）：一次 get\_property\_list() 与缓存，会分配属性字典。

# &#x20; 批量生成路径建议用显式模式或复用 owner。

# · sdel（扫描模式）：成本随“入边数 × 缓存成员数”增长。一帧里删除一个被上千个扫描模式 owner

# &#x20; 引用的目标，可能出现明显尖峰；高扇入关系请用显式模式。

# · sdel（引用者先删）：从目标向量里摘除条目，代价与该目标的入度线性相关。常规度数很小；

# &#x20; 只有“非常高的扇入 + 逐个删除 owner”的累计情况才可能接近平方级。这里刻意保留简单向量结构，

# &#x20; 等实测证明是热点再优化。

# · alink（自动）：与 slink 相同的表/建链成本，再给每个参与 owner/target 至多挂一份 GDExtension

# &#x20; instance binding。销毁清理由原生 free 回调驱动，不靠帧循环，因此没有每帧轮询成本；自动模式

# &#x20; 使用第二套链接表。

# · sdel 在混合模式下也会同步清掉自动链接登记。

# · flush\_sdel：O(缓冲数量)，加上引擎自己的延迟删除成本。

# · 内存：每条链接目标侧一个 BSLEntry、引用者侧一个 BSLOutEntry，不算哈希表开销约几十字节；

# &#x20; 扫描缓存存 StringName。自动模式的 binding 按参与节点增加一份小分配，不按链接重复。

# · 不要每帧重新建链：slink() / alink() / sdel() 不是每帧操作。“零成本”承诺指的是成员

# &#x20; 读取，不是链接变更。

# 

# 本地测试机（Intel i5-4670、8 GB DDR3-1600、GTX 660、Windows 11、Godot 4.8 dev、Vulkan Forward+）实测摘要：

# 

# · 10 万条显式链接：约 2.77 µs/条；

# · 10 万条自动链接：约 2.86–3.42 µs/条；

# · 2000 单位、每帧 5% 换目标：平均约 0.3 ms/帧，p99 约 0.48 ms；

# · 10000 单位、每帧 5% 换目标：平均约 1.7 ms/帧，p99 约 2.8 ms；

# · 单目标被 39720 个存活单位引用：删除后正确清空 39720/39720；

# · 10 万单位、每帧 5% 换目标在该机器上降到约 26 FPS，这一规模不适合作为 GDScript 每单位一节点的 60 FPS 目标。

# 

# 这些是本地合成测试；移动端、长时间内存增长，以及真实 RTS 的完整帧预算（渲染/物理/AI/联机）

# 仍需在真实项目中评估。

# 

# \---

# 

# 6\. 不被追踪的边界（必须知道）

# 

# · 函数内的局部变量。

# · Array、Dictionary、Packed\*Array、资源或嵌套对象里的元素。

# · 重新赋值后没有再次调用 slink() 或 alink() 的成员。

# · 只存在于 getter 或临时计算结果里的引用。

# · 原生 C++ 类里的普通 C++ 成员字段（它们不是属性；需要的话暴露为属性并用三参数模式）。

# · Resource 等引用计数资源不是目标类型；两个建链函数都只接受 Node。

# · 跨进程 / 联机引用。双链只是本进程的本地内存生命周期机制。

# · 场景树成员关系变化：自动链接不会因 remove\_child()/换父节点而清空，只在对象真正销毁时清空。

# 

# \---

# 

# 7\. 构建与安装

# 

# 目标版本

# 

# · 基于 godot-cpp 4.5 构建（扩展 API 报告 4.5.0 stable，C++17）。

# · 目标引擎：Godot 4.5 或更高；本地在 Godot 4.8 dev 上测试。

# · .gdextension 写的是 compatibility\_minimum = "4.5"。如需支持 Godot 4.3/4.4，请切换对应的

# &#x20; godot-cpp 分支重新构建，并在确认兼容后再调低这个值。

# 

# 本次发布包包含什么

# 

# 源码仓库本身不提交二进制。Godot Asset Store 发布 ZIP 包含：

# 

# · 压缩包根目录与 addons/bsl/LICENSE 的 MIT LICENSE。

# · addons/bsl/：bsl.gdextension、doc\_classes/BSL.xml、测试和两份 README。

# · addons/bsl/bin/ 下的 Windows x86\_64 与 Android arm64 预编译库（template\_debug 与

# &#x20; template\_release）。

# · 发布版 bsl.gdextension 只声明这四条库条目。

# 

# 本次发布不包含 Linux 预编译库，发布版 bsl.gdextension 也未声明 Linux。需要 Linux 的用户可

# 在 Linux 主机上用 godot-cpp 4.5 自行构建 linux.debug.x86\_64 / linux.release.x86\_64 并补回条目。

# 

# 仓库结构

# 

# ```text

# BiSafeLink/

# ├── .gdignore                 # 让外层 Godot 项目扫描不到这个独立插件仓库

# ├── LICENSE                   # MIT

# ├── SConstruct                # 独立构建脚本

# ├── docs/

# │   └── performance-test-report.md

# ├── src/

# │   ├── register\_types.h/.cpp

# │   └── bsl/

# │       ├── bsl\_types.h

# │       ├── bsl\_manager.h/.cpp

# │       └── bsl\_globals.h/.cpp

# ├── doc\_classes/

# │   └── BSL.xml

# ├── addons/bsl/

# │   ├── LICENSE

# │   ├── bsl.gdextension

# │   ├── README.md

# │   ├── README.zh-CN.md

# │   ├── bin/

# │   │   ├── windows/

# │   │   └── android/

# │   └── tests/

# │       ├── bsl\_test.gd

# │       ├── bsl\_test\_owner.gd

# │       ├── bsl\_test.tscn

# │       ├── bsl\_benchmark.tscn

# │       └── bsl\_rts\_benchmark.tscn

# ├── README.md                 # 英文文档

# └── README.zh-CN.md           # 本文件

# ```

# 

# 构建

# 

# SConstruct 按以下顺序查找 godot-cpp：环境变量 GODOT\_CPP\_PATH、本 SConstruct 旁的

# ./godot-cpp、本仓库同级的 ../godot-cpp。

# 

# Windows 使用 MSVC 时，SConstruct 会在加载 godot-cpp 之前把 TEMPFILEENCODING 设成系统 ANSI

# 代码页。SCons 4.11 默认把长命令的响应文件写成“不带 BOM 的 UTF-8”，而 MSVC 的

# cl.exe/link.exe/lib.exe 期望 ANSI、UTF-16 或带 BOM 的 UTF-8，所以中文路径可能乱码并报

# LNK1104。如果仍然遇到这个错误，请把工程放到纯英文路径下构建，或用

# subst X: "D:\\..." 把工程映射成英文盘符后从 X: 构建。

# 

# ```powershell

# \# 在 BiSafeLink 目录下，Windows

# $env:GODOT\_CPP\_PATH = "..\\godot-cpp"

# python -m SCons platform=windows target=template\_debug

# python -m SCons platform=windows target=template\_release

# ```

# 

# ```bash

# \# Android（需要 NDK；参数与外围项目一致）

# python -m SCons platform=android arch=arm64 target=template\_debug

# python -m SCons platform=android arch=arm64 target=template\_release

# 

# \# 可选 Linux（本次商店发布不包含；需在 Linux 主机构建）

# export GODOT\_CPP\_PATH=../godot-cpp

# scons platform=linux target=template\_debug

# scons platform=linux target=template\_release

# ```

# 

# 请使用 target=template\_debug / target=template\_release，.gdextension 里的文件名就是按这两

# 个目标写的。除非你自己补了对应库条目，不要用 target=editor。

# 

# Windows 下插件根目录的 编译.bat 会依次编译四项：Windows template\_debug、Windows

# template\_release、Android arm64 template\_debug、Android arm64 template\_release。Android 的

# GDExtension .so 由 SCons 调用 Android NDK 生成，APK/Gradle 打包用的 JDK 不参与这个 .so 的编译。

# 

# 发布产物

# 

# 平台 addons/bsl/bin/ 下的输出 商店 ZIP 是否包含

# Windows x86\_64 debug windows/bsl.windows.template\_debug.x86\_64.dll 是

# Windows x86\_64 release windows/bsl.windows.template\_release.x86\_64.dll 是

# Android arm64 debug android/libbsl.android.template\_debug.arm64.so 是

# Android arm64 release android/libbsl.android.template\_release.arm64.so 是

# Linux x86\_64 debug linux/libbsl.linux.template\_debug.x86\_64.so 否（需要时自行构建）

# Linux x86\_64 release linux/libbsl.linux.template\_release.x86\_64.so 否（需要时自行构建）

# 

# 安装到其他 Godot 项目

# 

# 1\. 解压商店 ZIP，或把 addons/bsl/ 整个复制到目标项目的 addons/bsl/。不要复制 .gdignore

# &#x20;  （它只属于独立源码仓库）。

# 2\. 确认 addons/bsl/bin/<平台>/ 下存在对应平台的二进制文件。

# 3\. 重启 Godot 编辑器，让 ClassDB 和 GDExtension 重新注册。

# 4\. reloadable = false：编辑器打开时重编不会热重载，需要重启。链接表是进程内 C++ 内存，

# &#x20;  重载后不会保留旧链接。

# 

# 插件不会触碰宿主项目的 src/、场景或其他 .gdextension。

# 

# \---

# 

# 8\. 最小使用示例

# 

# ```gdscript

# extends Node

# 

# var a: Node = null

# var b: Node = null

# 

# func \_ready() -> void:

# &#x20;   var target: Node = Node.new()

# &#x20;   target.name = "Target"

# &#x20;   add\_child(target)

# 

# &#x20;   a = BSL.slink(self, target)             # 扫描模式

# &#x20;   b = BSL.slink(self, target, "b")        # 精确模式

# 

# &#x20;   # 正常访问仍是原生 Node 引用：

# &#x20;   if a != null and a is Node:

# &#x20;       pass

# 

# &#x20;   BSL.sdel(target)                        # 同步清空 a 和 b，然后自动排队删除

# &#x20;   assert(a == null)

# &#x20;   assert(b == null)

# ```

# 

# 自动模式给 UI 使用（不改删除管线）：

# 

# ```gdscript

# extends Control

# 

# @onready var hp\_label: Label = $HP

# 

# var target\_ref: Node = null

# 

# func bind\_target(target: Node) -> void:

# &#x20;   target\_ref = BSL.alink(self, target, "target\_ref")

# 

# func \_on\_target\_native\_deleted() -> void:

# &#x20;   # 目标即使只是被普通 queue\_free() 删除，销毁完成后这里也会是 null

# &#x20;   if target\_ref == null:

# &#x20;       hp\_label.text = "--"

# ```

# 

# 更完整的冒烟测试（扫描模式、精确模式、值校验、空参数/重复删除/未注册节点、引用者先删，以及

# 自动模式的原生 free、queue\_free、引用者销毁、换父节点）位于 addons/bsl/tests/bsl\_test.gd，

# 可运行 addons/bsl/tests/bsl\_test.tscn。交互式批量性能测试位于

# addons/bsl/tests/bsl\_benchmark.tscn，RTS 风格换目标/高扇入压力场景位于

# addons/bsl/tests/bsl\_rts\_benchmark.tscn。

# 

# 这些场景已在作者本地测试机上编译并运行（硬件、原始日志与已知缺口见

# docs/performance-test-report.md）。同帧 owner+target 销毁、自动模式销毁时自定义 setter、

# 移动端性能与长时间内存增长等边界，仍需要按第 4 节说明在目标项目中验证。

# 

# \---

# 

# 9\. 与相关机制的定位对比

# 

# 机制 是什么 什么时候检查引用 目标销毁时自动置空 说明

# BSL / 双链（本插件） 原生 Node 成员 + 外部表（键为 ObjectID） 读取成员时从不检查；清理时做值校验 显式模式仅当走 sdel；自动模式在引擎真正销毁时 读取零开销；两种模式；自动模式依赖 GDExtension instance binding 回调；仅本进程；非线程安全

# ObjectID 64 位对象句柄，经 ObjectDB 解析 每次使用前 否，需要自己解析并判断 跨销毁安全，但它是整数句柄，不是引用

# is\_instance\_valid() 对对象引用做引擎查询 每次使用前手动调用 否 “检查后使用”之间仍有生命周期窗口；不遍历局部变量/容器

# UE UPROPERTY / TObjectPtr 与反射/GC 集成的对象引用 由引擎 GC 管理 在支持 GC/弱引用的语义下会 依赖 UE 的引擎 GC/反射；Godot 的对象模型不同

# Qt QPointer 指向 QObject 的受保护指针 访问时；QObject 销毁后自动置空 对 QObject 有效 依赖 Qt 的对象销毁通知；任意类型不可用

# 

# 双链的取舍很明确：读取免费、从不包装；所有登记成本都花在建链和销毁/删除时。显式模式接受 sdel

# 契约；自动模式则接受第 4 节列出的原生销毁回调风险，换取“不用改项目删除代码”的便利。

# 

# \---

# 

# 许可证

# 

# MIT，见 LICENSE。

# 

# ```

