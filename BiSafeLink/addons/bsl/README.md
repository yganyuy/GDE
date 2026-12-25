# \# BiSafeLink (BSL) / 双链

# 

# \*\*One line:\*\* a bidirectional safe-link plugin for Godot 4 GDExtension. A reference is a plain

# `Node` member (zero wrapper, zero per-frame lookup). It supports two modes: explicit links

# (`slink` + `sdel`) and automatic links (`alink`) that invalidate owner members when the engine

# natively destroys a linked node, without changing the project's deletion pipeline.

# 

# Documentation is provided in exactly two files:

# 

# \- English: this file (`README.md`)

# \- Chinese: \[`README.zh-CN.md`](README.zh-CN.md)

# 

# Both files are also copied into `addons/bsl/` so they travel with the distributed plugin folder.

# There is no editor setting and no runtime language switch.

# 

# \---

# 

# \## 1. What this plugin deliberately does and does not do

# 

# \- The hot path is a native Godot member access, e.g. `if a != null and a is HP: a.hp -= 10`.

# &#x20; BSL does not wrap the target and does not look anything up on access.

# \- Two link modes are tracked: \*\*explicit\*\* (`slink`) and \*\*automatic\*\* (`alink`). Plain assignment

# &#x20; is never intercepted.

# \- Explicit links are cleared synchronously by `sdel()` \*\*only when the target is deleted through

# &#x20; `sdel()`\*\*. Native `queue\_free()`, `free()`, scene unloading or removing a node from the tree

# &#x20; bypasses the explicit contract and is not repaired by the plugin.

# \- Automatic links (`alink`) use a GDExtension instance-binding destruction callback. When the

# &#x20; engine really destroys a linked target or owner, auto links are cleaned up automatically; no

# &#x20; `sdel()` call is needed. This is not a tree event: `remove\_child()` or reparenting a live node

# &#x20; does \*\*not\*\* clear an auto link.

# \- Neither mode connects to `tree\_exiting` / `tree\_exited` or polls every frame. No GC is used.

# &#x20; Explicit mode does not install any destruction hook; auto mode installs one instance binding per

# &#x20; participating node.

# \- No global reachability scan. No locking. Not thread-safe.

# \- Only direct \*\*member variables\*\* are guaranteed. Locals, arrays, dictionaries and nested object

# &#x20; graphs are not traversed.

# \- This version exposes six functions and no base classes, aliases or `ulink` helper.

# 

# \---

# 

# \## 2. Public API (six functions)

# 

# All six are static methods on the native class `BSL`:

# 

# ```gdscript

# BSL.slink(owner: Node, target: Node, member\_name: StringName = \&"") -> Node   # explicit

# BSL.alink(owner: Node, target: Node, member\_name: StringName = \&"") -> Node   # automatic

# BSL.sdel(node: Node) -> void

# BSL.is\_slink(node: Node) -> bool   # explicit or automatic participation

# BSL.is\_alink(node: Node) -> bool   # automatic participation only

# BSL.flush\_sdel() -> void

# ```

# 

# The extra query interfaces are exposed because mixed projects need to distinguish auto links from

# explicit links: is\_slink() is the general "is this node part of any link" check, while

# is\_alink() answers the narrower auto-mode question. Both are O(1) and have no side effects.

# 

# Why BSL.slink(...) and not a bare global slink(...)?

# 

# GDScript global-scope functions are built-in Godot utility functions. A GDExtension cannot register

# new ones. In the godot-cpp version used by this workspace (extension API 4.5.0),

# ClassDB::bind\_static\_method("@GlobalScope", ...) fails with

# Class '@GlobalScope' doesn't exist. because godot-cpp looks the class up in its own extension

# class table. The fallback required by the original design is therefore the primary entry point

# here: static methods on BSL.

# 

# No GDScript autoload or script shim is required.

# 

# In-editor class reference (XML docs)

# 

# The Godot editor's integrated class reference is generated from

# doc\_classes/BSL.xml, which is compiled into the debug/editor DLL through

# GodotCPPDocData (release template builds omit it). After rebuilding the plugin and restarting

# the editor, open Godot's help (F1) and search for BSL, or Ctrl+Click the class name in a script.

# 

# The XML class reference is Chinese, matching the surrounding project's doc\_classes files.

# GDExtension class documentation has one XML per class and no per-plugin language switch, so the

# English documentation remains README.md (and this file). To show English text in the editor help,

# replace the XML content and rebuild. If the docs do not appear, check that the DLL in use was

# rebuilt with target=template\_debug/editor, not only template\_release, and restart the editor.

# 

# slink(owner, target, member\_name = "")

# 

# · Returns target itself on success (the exact native Node, not a wrapper).

# · owner is the node that holds the member; target is the node being referenced.

# · Two arguments (member\_name empty): scan mode. The first scan link for an owner caches its

# &#x20; direct script member names (PROPERTY\_USAGE\_SCRIPT\_VARIABLE). On deletion, BSL iterates that

# &#x20; cache and clears members whose current value is still the target.

# · Three arguments: explicit mode. On deletion, BSL only checks and clears the named member; O(1)

# &#x20; per link. Linking the same (owner, member) to a new target replaces the previous registration

# &#x20; for that member.

# · Before clearing in either mode, BSL checks the current value again. If a was reassigned to a

# &#x20; new target, deleting the old target does not clear a.

# · Returns null and does nothing when owner or target is null/invalid, or when either node

# &#x20; is already pending deletion (sdel called) or queued for deletion.

# · The call style a = BSL.slink(self, target, "a") is safe: slink() runs before the assignment,

# &#x20; so BSL must not require the member to already equal target at link time.

# 

# alink(owner, target, member\_name = "")

# 

# · Same arguments, return value and scan/explicit member rules as slink(), but creates an

# &#x20; automatic link instead of an explicit one.

# · When the target is destroyed by the engine (queue\_free(), free(), scene teardown, etc.), every

# &#x20; tracked owner member is cleared with the same value check; no sdel() call is needed.

# · When the owner is destroyed by the engine, its auto outgoing registrations are removed from the

# &#x20; target tables.

# · remove\_child() and reparenting a live node do not clear auto links; only real object

# &#x20; destruction does. This makes auto mode a good fit for UI references and pooled/live objects.

# · A live target in the delete buffer or already queued for deletion is rejected just like in

# &#x20; slink(). A duplicate (owner, target, member) auto link returns the target without creating

# &#x20; another entry.

# · Auto mode attaches one GDExtension instance binding to each participating owner/target (small

# &#x20; extra memory per node). It does not add nodes, connect tree signals, or poll.

# · Mixing modes on the same member is allowed, but only same-mode explicit member registrations are

# &#x20; replaced when relinking. Registrations in the other mode can remain until the old target is

# &#x20; destroyed; the value guard still prevents a wrong clear.

# · See the auto-mode risks in section 4 before using it as a base-layer contract.

# 

# sdel(node)

# 

# 1\. Clears all incoming links (explicit and automatic): every tracked owner member pointing at

# &#x20;  node is set to null synchronously (with the value check).

# 2\. Removes node's own outgoing registrations from every target table (both modes).

# 3\. Clears the node's scan cache.

# 4\. Appends node's ObjectID to the delete buffer, then automatically flushes the buffer to

# &#x20;  queue\_free() when the outermost sdel() call finishes.

# 

# sdel(null) is a no-op. sdel() on a valid node with no links is allowed; it still queues the node

# for deletion with queue\_free() (safe delete is the deletion entry, not only a bookkeeping

# function). Repeated sdel() is ignored or harmless. No manual flush\_sdel() call is required;

# queue\_free() itself defers the actual release to the end of the frame. Auto links do not require

# sdel(); it is provided for explicit links and mixed projects.

# 

# is\_slink(node)

# 

# Returns true when node participates in any tracked link: an explicit or automatic owner with

# outgoing links, a target with incoming links, or a node currently inside an sdel()/auto-cleanup

# pass. Returns false for null/invalid nodes and for nodes with no registration. After cleanup

# finishes, the node's links are gone and this returns false. This is an O(1) table lookup; it does

# not modify links and never creates a node.

# 

# For explicit links, use it when a node decides how to delete itself:

# 

# ```gdscript

# if BSL.is\_slink(self):

# &#x20;   BSL.sdel(self)

# else:

# &#x20;   queue\_free()

# ```

# 

# Auto-linked nodes do not need this branch: native queue\_free() is enough. Do not check only

# incoming links for explicit mode: an owner that merely references another node must still take the

# sdel branch, otherwise its outgoing registrations would be left behind.

# 

# is\_alink(node)

# 

# Returns true only when node participates in an automatic link (alink) as owner or target, or is

# currently being cleaned up by the auto destruction callback. Returns false for explicit-only nodes,

# null/invalid nodes and unregistered nodes. O(1), no side effects.

# 

# flush\_sdel()

# 

# Optional compatibility entry that hands every buffered ObjectID that still resolves to a Node

# to queue\_free(). sdel() already auto-flushes at the end of its outermost call, so this is

# normally a safe no-op and does not need to be called by scripts. Auto-link destruction cleanup does

# not use this buffer. Actual destruction always happens at the end of the current frame (or at the

# engine's normal deferred-free point), because it uses queue\_free(). Therefore:

# 

# · Member nulling is synchronous at sdel().

# · Memory release is delayed until the engine's deferred free, even after sdel() auto-flushes.

# · is\_instance\_valid(node) may still be true during the frame in which sdel() ran.

# · No per-frame callback or GDScript-side flush loop is used.

# · Calling flush\_sdel() from inside a setter invoked by sdel() is deferred until the current

# &#x20; clear pass and queued deletions finish.

# 

# \---

# 

# 3\. Two-argument vs three-argument mode

# 

# &#x20;Two arguments (member\_name empty) Three arguments (member\_name non-empty)

# Purpose Convenience: clear every direct script member that still points at the target Precision / low deletion cost

# Link-time cost First link per owner scans get\_property\_list() once and caches names; later links O(1) average O(1) average table operation; no property scan

# Delete-time cost O(incoming links × cached members of that owner) O(incoming links), one property get/set each

# Finds Direct GDScript script variables only Exactly the named member/property

# Untyped GDScript var a Supported (NIL-typed candidates are cached) Supported if the name is correct

# C++ plain member fields Not visible Use a property exposed via ADD\_PROPERTY and its setter

# Value guard Yes, before clearing Yes, before clearing

# Relinking the same member to a new target A scan link for the old target remains until the old target is deleted; the value guard prevents a wrong clear The old explicit registration of (owner, member) is removed and replaced

# 

# The two modes are independent: an owner can have both kinds of entries for the same target. There

# is no deep recursion and no inspection of arrays or dictionaries.

# 

# \---

# 

# 4\. Ownership, lifecycle and contracts

# 

# Explicit mode: both sides must use sdel(). The contract is caller-driven and has no

# destruction hook.

# 

# · Target dies first (explicit): BSL.sdel(target) clears owner members, removes target's own

# &#x20; edges, and automatically queues the target with queue\_free().

# · Owner dies first (explicit): BSL.sdel(owner) removes the owner's outgoing registrations and

# &#x20; clears links pointing at the owner. A later target deletion does not crash.

# · Native deletion of an explicit owner: the reverse table stores only ObjectID. During a

# &#x20; later sdel(target), ObjectDB::get\_instance() is checked; a dead owner's entries are discarded

# &#x20; without touching a wild pointer.

# · Native deletion of an explicit target: BSL gets no notification, so the member is not cleared

# &#x20; and the table entry is not automatically swept. The member behaves like Godot's normal

# &#x20; freed-object reference and the stale ObjectID key is harmless (it never resolves to a new

# &#x20; object). It only costs memory until some later clean-up or process exit.

# · Repeated sdel() / null / unregistered node: handled idempotently as described above.

# · Re-entrancy: clearing calls Object.set(), which may run a GDScript setter that calls

# &#x20; slink(), alink(), sdel() or flush\_sdel(). Tables are snapshotted before user code runs;

# &#x20; nested sdel() calls are queued; nested flush\_sdel() is deferred. Clearing never iterates a

# &#x20; live container while user code can mutate it.

# · Property setters: if a member has a custom setter, clearing it runs that setter. BSL checks

# &#x20; the return value only implicitly; a setter that rejects null can prevent the clear.

# · Owner's script changes or loses the property: the cached names are for the owner's script at

# &#x20; the first scan link. Missing properties simply fail the value check/set. Re-link after changing a

# &#x20; script.

# · No tree events: removing and re-adding a node (reparenting) does not delete it; sdel() is

# &#x20; the explicit delete call and must not be put in tree\_exited as a generic cleanup.

# · Not thread-safe: timing and thread confinement belong to the caller.

# 

# Automatic mode: no sdel() is required. alink() attaches a GDExtension instance binding to

# each participating owner and target. When the engine actually destroys either object, its free

# callback removes the auto-link registrations and clears surviving owner members with the same value

# check. Only auto links are auto-cleaned; explicit links still follow the explicit contract above.

# 

# Auto-mode risks and limits

# 

# · Cleanup runs inside a native destruction callback. Clearing a member calls Object.set(),

# &#x20; which may run a GDScript setter at destruction time. This is the highest-risk area: test custom

# &#x20; setters, owner/target destroyed in the same frame, scene tree teardown and UI teardown on the

# &#x20; actual Godot version (4.8 in this project).

# · Same-frame owner + target destruction is best-effort. BSL skips owners already marked as

# &#x20; dying, but if a child callback reaches a parent that is mid-destruction and not yet marked, a

# &#x20; setter could observe teardown-time state. Do not rely on member-clearing side effects during bulk

# &#x20; teardown.

# · Engine API dependency. The GDExtension instance-binding API exists in the 4.5+ API compiled

# &#x20; here, but its teardown behavior must be verified on the target engine version; this release does

# &#x20; not claim exhaustive teardown coverage on mobile or every teardown ordering.

# · Plugin unload with live objects. Auto mode keeps native callbacks attached to linked nodes.

# &#x20; If the extension library is unloaded while linked objects still live, a later free callback would

# &#x20; point into unloaded code. This plugin uses reloadable = false; do not keep live auto links

# &#x20; across plugin unload/shutdown. Normal scene teardown before extension shutdown is expected to be

# &#x20; safe, but verify it in the host project.

# · Leaving the tree is not destruction. remove\_child() and reparenting do not clear auto

# &#x20; links. Only real object destruction does; a node removed and later freed still gets its binding

# &#x20; callback at actual free time.

# · Mixing explicit and auto mode on one member. Relinking replaces registrations in the same

# &#x20; mode only. An old-mode registration can remain until that old target is destroyed; the value

# &#x20; guard prevents clearing the new target, but bookkeeping is not fully cross-mode-replaced.

# · No per-frame overhead, but more link-time state. Auto mode adds one native binding per

# &#x20; participating node and a second pair of tables. Public arrays/dictionaries/locals remain

# &#x20; untracked, and auto mode is not thread-safe or cross-process.

# 

# \---

# 

# 5\. Performance notes and measured test report

# 

# Hardware details, raw logs, measured results and known limits for this project's test runs are in

# docs/performance-test-report.md. The notes below describe the

# cost model; the report records what was actually observed on the test machine.

# 

# · Member read/write: zero plugin overhead; the member is a native Node reference.

# · Nodes that never use BSL: zero overhead; no callbacks, no polling, no per-node registration.

# · slink (explicit): average O(1) hash/vector work plus a small dedupe scan of the owner's

# &#x20; outgoing list. The owner index also avoids scanning every target table when an owner is deleted.

# · slink (scan, first time per owner): one get\_property\_list() pass and cache; this allocates

# &#x20; property dictionaries. For spawn-heavy paths, prefer explicit mode or reuse owners.

# · sdel (scan): cost grows with incoming links × cached member count. Deleting a target referenced

# &#x20; by thousands of scan-mode owners in one frame can produce a visible spike. Use explicit mode for

# &#x20; high-fan-in relations.

# · sdel (owner-first) removes entries from target vectors; Vector removal is linear in the

# &#x20; target's incoming degree. Typical degrees are small; only very high fan-in plus deleting owners

# &#x20; one by one can approach quadratic cumulative cost. The simple vector layout was kept on purpose;

# &#x20; only optimize after profiling.

# · alink (auto): same table/link cost as slink, plus at most one GDExtension instance binding per

# &#x20; participating owner/target. Destruction cleanup is driven by the native free callback, not by a

# &#x20; frame loop; there is no polling cost per frame. Auto mode adds a second pair of link tables.

# · sdel also synchronously drains auto-link entries when both modes are mixed.

# · flush\_sdel: O(buffer size), plus the engine's own deferred deletion cost.

# · Memory per link: one BSLEntry on the target side plus one BSLOutEntry on the owner side;

# &#x20; roughly tens of bytes excluding hash overhead. Scan caches store StringNames. Auto-mode

# &#x20; bindings add a small allocation per participating node, not per link.

# · Do not relink every frame: slink()/alink()/sdel() are not meant to be per-frame operations.

# &#x20; The zero-cost promise applies to member reads, not to link churn.

# 

# Measured summary from the local test machine (Intel i5-4670, 8 GB DDR3-1600, GTX 660, Windows 11,

# Godot 4.8 dev, Vulkan Forward+):

# 

# · 100,000 explicit links: \~2.77 µs/link.

# · 100,000 automatic links: \~2.86–3.42 µs/link.

# · 2,000 units, 5% retarget per frame: avg \~0.3 ms/frame, p99 \~0.48 ms.

# · 10,000 units, 5% retarget per frame: avg \~1.7 ms/frame, p99 \~2.8 ms.

# · One target referenced by 39,720 live units: deletion cleared all 39,720 references correctly.

# · 100,000 units with 5% retarget per frame dropped to \~26 fps on this machine; that scale is not a

# &#x20; supported 60 fps target for GDScript Node-per-unit workloads.

# 

# These are synthetic local tests; mobile, long-duration memory growth and full RTS frame budgets

# (rendering/physics/AI/networking) remain to be profiled in real projects.

# 

# \---

# 

# 6\. What is not tracked (hard boundary)

# 

# · Local variables inside functions.

# · Elements of Array, Dictionary, Packed\*Array, resources or nested objects.

# · A member that is reassigned without calling slink() or alink() again.

# · Values held only behind a getter or computed on demand.

# · Plain C++ member fields of a native class (they are not properties; expose a property and use

# &#x20; three-argument mode if you need this).

# · Reference-counted resources (Resource) are not the target type; both link functions accept

# &#x20; Node only.

# · Cross-process / multiplayer references. BSL is a local process memory-lifetime mechanism only.

# · Tree membership changes: auto links survive remove\_child()/reparenting and are cleared only on

# &#x20; actual object destruction.

# 

# \---

# 

# 7\. Build and install

# 

# Target version

# 

# · Built against godot-cpp 4.5 (extension API reports 4.5.0 stable, C++17).

# · Intended engine: Godot 4.5 or newer; tested locally on Godot 4.8 dev.

# · .gdextension declares compatibility\_minimum = "4.5". To support Godot 4.3/4.4, switch to the

# &#x20; matching godot-cpp branch, rebuild, and lower the value only after verifying compatibility.

# 

# What is included in this release package

# 

# The source repository itself does not commit binaries. The Godot Asset Store release ZIP includes:

# 

# · LICENSE (MIT) at the archive root and under addons/bsl/LICENSE.

# · addons/bsl/ with bsl.gdextension, doc\_classes/BSL.xml, tests and both READMEs.

# · Prebuilt libraries for Windows x86\_64 and Android arm64 (both template\_debug and

# &#x20; 

