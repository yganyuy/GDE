#pragma once

#include "bsl_types.h"

#include <godot_cpp/classes/node.hpp>
#include <godot_cpp/templates/hash_map.hpp>
#include <godot_cpp/templates/hash_set.hpp>
#include <godot_cpp/templates/vector.hpp>

namespace godot {

// Global reverse-link table, owner index, scan cache and delete buffer.
// All keys are ObjectIDs; no raw Node pointer is ever stored.
class BSLManager {
public:
    static void initialize();
    static void shutdown();
    static BSLManager *get_singleton();

    Node *slink(Node *owner, Node *target, const StringName &member_name);
    Node *alink(Node *owner, Node *target, const StringName &member_name);
    void sdel(Node *node);
    bool is_slink(Node *node) const;
    bool is_alink(Node *node) const;
    void flush_sdel();

    // Called from the GDExtension instance-binding free callback while an
    // auto-linked object is being destroyed. The id is the dead object's id;
    // no pointer to the dying object is used here.
    void handle_auto_object_destroyed(const ObjectID &id);

private:
    BSLManager() = default;
    ~BSLManager() = default;
    BSLManager(const BSLManager &) = delete;
    BSLManager &operator=(const BSLManager &) = delete;

    static BSLManager *singleton;

    // target ObjectID -> entries of owners referencing that target.
    HashMap<ObjectID, Vector<BSLEntry>> reverse_links;
    // owner ObjectID -> entries of targets referenced by that owner.
    HashMap<ObjectID, Vector<BSLOutEntry>> owner_links;
    // Auto-link (alink) tables. They are separated from explicit links so a
    // native destruction only invalidates auto links, never explicit ones.
    HashMap<ObjectID, Vector<BSLEntry>> auto_reverse_links;
    HashMap<ObjectID, Vector<BSLOutEntry>> auto_owner_links;
    // owner ObjectID -> cached direct script member names (scan mode only).
    HashMap<ObjectID, Vector<StringName>> cached_members;
    // ObjectIDs that already have our GDExtension instance binding.
    HashSet<ObjectID> auto_bound;
    // ObjectIDs whose instance-binding free callback is being processed or is
    // queued. New alink calls must reject them.
    HashSet<ObjectID> auto_dying;
    Vector<ObjectID> pending_auto_delete;
    bool processing_auto_delete = false;

    Vector<ObjectID> delete_buffer;

    // IDs already accepted by sdel and not flushed yet. Used as a dedupe set
    // and to reject new links to nodes waiting for deferred deletion.
    HashSet<ObjectID> pending_delete;
    // Re-entrant sdel calls are queued and drained by the outer call.
    Vector<ObjectID> pending_sdel;
    bool processing_sdel = false;
    bool flush_requested = false;

    void _ensure_scan_cache(const ObjectID &owner_id, Node *owner);
    void _process_delete(const ObjectID &id);
    void _flush_internal();

    void _clear_scanned_members(const ObjectID &owner_id, const ObjectID &target_id);
    void _clear_member_if_target(const ObjectID &owner_id, const StringName &member_name, const ObjectID &target_id);

    void _remove_reverse_entry(const ObjectID &target_id, const ObjectID &owner_id, const StringName &member_name);
    void _remove_out_entry(const ObjectID &owner_id, const ObjectID &target_id, const StringName &member_name);
    void _drop_dead_owner(const ObjectID &owner_id);

    bool _ensure_auto_binding(const ObjectID &id);
    void _process_auto_delete(const ObjectID &id);
    void _remove_auto_reverse_entry(const ObjectID &target_id, const ObjectID &owner_id, const StringName &member_name);
    void _remove_auto_out_entry(const ObjectID &owner_id, const ObjectID &target_id, const StringName &member_name);
    void _drop_dead_auto_owner(const ObjectID &owner_id);
};

} // namespace godot
