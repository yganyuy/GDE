#pragma once

#include <godot_cpp/core/object_id.hpp>
#include <godot_cpp/variant/string_name.hpp>

namespace godot {

// One link stored on the target side (target -> owners).
// member_name is empty for the two-argument (scan) mode.
struct BSLEntry {
    ObjectID owner_id;
    StringName member_name;
};

// Mirror entry stored on the owner side (owner -> targets).
// Keeping this index makes sdel(owner) proportional to the owner's own links
// instead of scanning every target table.
struct BSLOutEntry {
    ObjectID target_id;
    StringName member_name;
};

} // namespace godot
