#pragma once

#include <godot_cpp/classes/ref_counted.hpp>
#include <godot_cpp/core/class_db.hpp>
#include <godot_cpp/variant/string_name.hpp>

namespace godot {

class Node;

// Class BSL exists only to expose the public functions as static methods:
//   BSL.slink(...), BSL.alink(...), BSL.sdel(...), BSL.is_slink(...),
//   BSL.is_alink(...), BSL.flush_sdel()
// Bare GDScript global functions cannot be registered by a GDExtension.
class BSL : public RefCounted {
    GDCLASS(BSL, RefCounted)

protected:
    static void _bind_methods();

public:
    BSL() = default;
    ~BSL() = default;

    static Node *slink(Node *owner, Node *target, const StringName &member_name = StringName());
    static Node *alink(Node *owner, Node *target, const StringName &member_name = StringName());
    static void sdel(Node *node);
    static bool is_slink(Node *node);
    static bool is_alink(Node *node);
    static void flush_sdel();
};

} // namespace godot
