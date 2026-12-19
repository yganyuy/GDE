#include "bsl_manager.h"

#include <godot_cpp/classes/global_constants.hpp>
#include <godot_cpp/core/object.hpp>
#include <godot_cpp/variant/typed_array.hpp>
#include <godot_cpp/variant/variant.hpp>

namespace godot {

BSLManager *BSLManager::singleton = nullptr;

void BSLManager::initialize() {
    if (singleton == nullptr) {
        singleton = new BSLManager();
    }
}

void BSLManager::shutdown() {
    if (singleton != nullptr) {
        delete singleton;
        singleton = nullptr;
    }
}

BSLManager *BSLManager::get_singleton() {
    return singleton;
}

Node *BSLManager::slink(Node *owner, Node *target, const StringName &member_name) {
    if (owner == nullptr || target == nullptr) {
        return nullptr;
    }

    const ObjectID owner_id(owner->get_instance_id());
    const ObjectID target_id(target->get_instance_id());
    if (!owner_id.is_valid() || !target_id.is_valid()) {
        return nullptr;
    }

    // Invalid/empty arguments return null. A node already accepted by sdel is
    // logically dead even before flush; do not build a new edge to it because
    // that edge would bypass its clear pass.
    if (pending_delete.has(owner_id) || pending_delete.has(target_id)) {
        return nullptr;
    }
    if (owner->is_queued_for_deletion() || target->is_queued_for_deletion()) {
        return nullptr;
    }

    if (member_name.is_empty()) {
        _ensure_scan_cache(owner_id, owner);

        // get_property_list() can run script code in theory. Re-check after
        // the scan so a script that deleted itself cannot leave a dead edge.
        Object *owner_obj = ObjectDB::get_instance(owner_id);
        Object *target_obj = ObjectDB::get_instance(target_id);
        if (owner_obj == nullptr || target_obj == nullptr ||
                owner_obj->is_queued_for_deletion() || target_obj->is_queued_for_deletion() ||
                pending_delete.has(owner_id) || pending_delete.has(target_id)) {
            return nullptr;
        }
    } else {
        // A member can hold only one value, so an explicit link to a new
        // target replaces any older explicit link of this (owner, member)
        // pair on another target. Value checking still protects deletion.
        auto owner_it = owner_links.find(owner_id);
        if (owner_it != owner_links.end()) {
            Vector<BSLOutEntry> old_edges = owner_it->value;
            for (int64_t i = 0; i < old_edges.size(); i++) {
                const BSLOutEntry &old_edge = old_edges[i];
                if (old_edge.member_name == member_name && old_edge.target_id != target_id) {
                    _remove_reverse_entry(old_edge.target_id, owner_id, member_name);
                    _remove_out_entry(owner_id, old_edge.target_id, member_name);
                }
            }
        }
    }

    // De-duplicate by scanning the owner's outgoing list (normally tiny).
    // Scanning the target's incoming vector here would make building N links
    // to one popular target O(N^2).
    auto existing_it = owner_links.find(owner_id);
    if (existing_it != owner_links.end()) {
        const Vector<BSLOutEntry> &existing = existing_it->value;
        for (int64_t i = 0; i < existing.size(); i++) {
            if (existing[i].target_id == target_id && existing[i].member_name == member_name) {
                return target;
            }
        }
    }

    const BSLEntry reverse_entry = { owner_id, member_name };
    reverse_links[target_id].push_back(reverse_entry);

    const BSLOutEntry out_entry = { target_id, member_name };
    owner_links[owner_id].push_back(out_entry);

    return target;
}

void BSLManager::_ensure_scan_cache(const ObjectID &owner_id, Node *owner) {
    if (cached_members.has(owner_id)) {
        return;
    }

    // Reserve the key before calling get_property_list() so a re-entrant
    // call sees a cache entry and does not recurse into another scan.
    Vector<StringName> empty_cache;
    cached_members[owner_id] = empty_cache;

    Vector<StringName> members;
    TypedArray<Dictionary> properties = owner->get_property_list();
    for (int64_t i = 0; i < properties.size(); i++) {
        Dictionary property = properties[i];
        const int usage = (int)property.get("usage", 0);
        if ((usage & PROPERTY_USAGE_SCRIPT_VARIABLE) == 0) {
            continue;
        }

        const int type = (int)property.get("type", Variant::NIL);
        // Typed plain values can never hold a Node. Untyped GDScript members
        // are reported as NIL, so NIL must stay in the candidate set.
        if (type != Variant::OBJECT && type != Variant::NIL) {
            continue;
        }

        const String name = property.get("name", String());
        if (!name.is_empty()) {
            members.push_back(StringName(name));
        }
    }

    cached_members[owner_id] = members;
}

void BSLManager::_clear_member_if_target(
        const ObjectID &owner_id,
        const StringName &member_name,
        const ObjectID &target_id) {
    Object *owner_obj = ObjectDB::get_instance(owner_id);
    if (owner_obj == nullptr) {
        return;
    }
    Node *owner = Object::cast_to<Node>(owner_obj);
    if (owner == nullptr) {
        return;
    }

    // Mandatory value check: only clear when the member still points to the
    // exact object being deleted. A reassigned member keeps its new target.
    Variant current = owner->get(member_name);
    if (current.get_type() != Variant::OBJECT) {
        return;
    }
    const ObjectID current_id = current;
    if (current_id == target_id) {
        owner->set(member_name, Variant());
    }
}

void BSLManager::_clear_scanned_members(const ObjectID &owner_id, const ObjectID &target_id) {
    auto cache_it = cached_members.find(owner_id);
    if (cache_it == cached_members.end()) {
        return;
    }

    // Copy because setting a member can run script code that re-enters BSL.
    Vector<StringName> members = cache_it->value;
    for (int64_t i = 0; i < members.size(); i++) {
        _clear_member_if_target(owner_id, members[i], target_id);
    }
}

void BSLManager::_process_delete(const ObjectID &id) {
    // Both deletion orders use this same function:
    //   target first -> this step clears the member variables of its owners;
    //   owner first  -> step 2 removes the owner's entries from target tables.
    //
    // 1. Clear incoming links: every owner whose member points at id.
    auto reverse_it = reverse_links.find(id);
    if (reverse_it != reverse_links.end()) {
        // Snapshot: owner->set() can run script setters which may mutate the
        // tables through re-entrant slink/sdel calls.
        Vector<BSLEntry> entries = reverse_it->value;
        for (int64_t i = 0; i < entries.size(); i++) {
            const BSLEntry &entry = entries[i];

            Object *owner_obj = ObjectDB::get_instance(entry.owner_id);
            if (owner_obj == nullptr) {
                // The owner was deleted natively. Drop all of its bookkeeping;
                // a dead ObjectID never points at a new object.
                _drop_dead_owner(entry.owner_id);
                continue;
            }

            if (entry.member_name.is_empty()) {
                _clear_scanned_members(entry.owner_id, id);
            } else {
                _clear_member_if_target(entry.owner_id, entry.member_name, id);
            }

            // Keep the mirrored owner -> target index in sync.
            _remove_out_entry(entry.owner_id, id, entry.member_name);
        }
        reverse_links.erase(id);
    }

    // 2. Clear outgoing links: id was an owner as well.
    auto owner_it = owner_links.find(id);
    if (owner_it != owner_links.end()) {
        Vector<BSLOutEntry> outgoing = owner_it->value;
        for (int64_t i = 0; i < outgoing.size(); i++) {
            const BSLOutEntry &out_entry = outgoing[i];
            if (out_entry.target_id == id) {
                continue; // Self-link was already removed in step 1.
            }
            _remove_reverse_entry(out_entry.target_id, id, out_entry.member_name);
        }
        owner_links.erase(id);
    }

    // 3. A deleted owner cannot keep a scan cache.
    cached_members.erase(id);

    // 4. Defer actual release to the next flush at a safe point.
    delete_buffer.push_back(id);
}

void BSLManager::sdel(Node *node) {
    // Null argument is a no-op. A valid but unregistered node has no table
    // entries at all; it is still buffered and deleted by flush (safe delete).
    if (node == nullptr) {
        return;
    }

    const ObjectID id(node->get_instance_id());
    if (!id.is_valid()) {
        return;
    }

    // Repeated sdel before flush is a no-op. A node already pending deletion
    // is never cleared twice.
    if (pending_delete.has(id)) {
        return;
    }
    pending_delete.insert(id);
    pending_sdel.push_back(id);

    // Re-entrant call (for example from a GDScript property setter invoked
    // while clearing a member). The outer call drains the queue.
    if (processing_sdel) {
        return;
    }

    processing_sdel = true;
    int64_t index = 0;
    while (index < pending_sdel.size()) {
        const ObjectID current = pending_sdel[index];
        index += 1;
        _process_delete(current);
    }
    pending_sdel.clear();
    processing_sdel = false;

    // Auto-flush at the end of the outermost sdel call. queue_free() itself is
    // deferred by the engine to the end of the frame, so no per-frame callback
    // or GDScript-side flush call is needed. Any flush requested from a setter
    // during the clear pass is covered by this same flush.
    flush_requested = false;
    _flush_internal();
}

bool BSLManager::is_slink(Node *node) const {
    if (node == nullptr) {
        return false;
    }
    const ObjectID id(node->get_instance_id());
    if (!id.is_valid()) {
        return false;
    }

    // A node in the delete buffer is already committed to the safe-delete path.
    if (pending_delete.has(id)) {
        return true;
    }

    // "Participating" means either role: an owner with outgoing links, or a
    // target with incoming links. Checking only incoming links would make a
    // pure owner take the native queue_free branch and leave stale out-edges.
    if (owner_links.has(id)) {
        const Vector<BSLOutEntry> &outs = owner_links[id];
        if (!outs.is_empty()) {
            return true;
        }
    }
    if (reverse_links.has(id)) {
        const Vector<BSLEntry> &ins = reverse_links[id];
        if (!ins.is_empty()) {
            return true;
        }
    }
    return false;
}

void BSLManager::flush_sdel() {
    if (processing_sdel) {
        // Never flush in the middle of a clear pass; do it after the queue.
        flush_requested = true;
        return;
    }
    _flush_internal();
}

void BSLManager::_flush_internal() {
    if (delete_buffer.is_empty()) {
        return;
    }

    Vector<ObjectID> ids = delete_buffer;
    delete_buffer.clear();

    for (int64_t i = 0; i < ids.size(); i++) {
        const ObjectID id = ids[i];
        pending_delete.erase(id);

        Object *obj = ObjectDB::get_instance(id);
        if (obj == nullptr) {
            continue; // Already freed natively (bypassing sdel); discard safely.
        }
        Node *node = Object::cast_to<Node>(obj);
        if (node == nullptr) {
            continue;
        }
        if (!node->is_queued_for_deletion()) {
            node->queue_free();
        }
    }
}

void BSLManager::_remove_reverse_entry(
        const ObjectID &target_id,
        const ObjectID &owner_id,
        const StringName &member_name) {
    auto it = reverse_links.find(target_id);
    if (it == reverse_links.end()) {
        return;
    }

    Vector<BSLEntry> &entries = it->value;
    for (int64_t i = entries.size() - 1; i >= 0; i--) {
        if (entries[i].owner_id == owner_id && entries[i].member_name == member_name) {
            entries.remove_at(i);
        }
    }
    if (entries.is_empty()) {
        reverse_links.erase(target_id);
    }
}

void BSLManager::_remove_out_entry(
        const ObjectID &owner_id,
        const ObjectID &target_id,
        const StringName &member_name) {
    auto it = owner_links.find(owner_id);
    if (it == owner_links.end()) {
        return;
    }

    Vector<BSLOutEntry> &entries = it->value;
    for (int64_t i = entries.size() - 1; i >= 0; i--) {
        if (entries[i].target_id == target_id && entries[i].member_name == member_name) {
            entries.remove_at(i);
        }
    }
    if (entries.is_empty()) {
        owner_links.erase(owner_id);
    }
}

void BSLManager::_drop_dead_owner(const ObjectID &owner_id) {
    auto owner_it = owner_links.find(owner_id);
    if (owner_it != owner_links.end()) {
        Vector<BSLOutEntry> outgoing = owner_it->value;
        for (int64_t i = 0; i < outgoing.size(); i++) {
            const BSLOutEntry &out_entry = outgoing[i];
            _remove_reverse_entry(out_entry.target_id, owner_id, out_entry.member_name);
        }
        owner_links.erase(owner_id);
    }
    cached_members.erase(owner_id);
}

} // namespace godot
