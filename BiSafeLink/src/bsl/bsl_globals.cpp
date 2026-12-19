#include "bsl_globals.h"

#include "bsl_manager.h"

#include <godot_cpp/classes/node.hpp>

using namespace godot;

void BSL::_bind_methods() {
    ClassDB::bind_static_method(
            get_class_static(),
            D_METHOD("slink", "owner", "target", "member_name"),
            &BSL::slink,
            DEFVAL(StringName()));

    ClassDB::bind_static_method(
            get_class_static(),
            D_METHOD("alink", "owner", "target", "member_name"),
            &BSL::alink,
            DEFVAL(StringName()));

    ClassDB::bind_static_method(
            get_class_static(),
            D_METHOD("sdel", "node"),
            &BSL::sdel);

    ClassDB::bind_static_method(
            get_class_static(),
            D_METHOD("is_slink", "node"),
            &BSL::is_slink);

    ClassDB::bind_static_method(
            get_class_static(),
            D_METHOD("is_alink", "node"),
            &BSL::is_alink);

    ClassDB::bind_static_method(
            get_class_static(),
            D_METHOD("flush_sdel"),
            &BSL::flush_sdel);
}

Node *BSL::slink(Node *owner, Node *target, const StringName &member_name) {
    BSLManager *manager = BSLManager::get_singleton();
    if (manager == nullptr) {
        return nullptr;
    }
    return manager->slink(owner, target, member_name);
}

Node *BSL::alink(Node *owner, Node *target, const StringName &member_name) {
    BSLManager *manager = BSLManager::get_singleton();
    if (manager == nullptr) {
        return nullptr;
    }
    return manager->alink(owner, target, member_name);
}

void BSL::sdel(Node *node) {
    BSLManager *manager = BSLManager::get_singleton();
    if (manager != nullptr) {
        manager->sdel(node);
    }
}

bool BSL::is_slink(Node *node) {
    BSLManager *manager = BSLManager::get_singleton();
    if (manager == nullptr) {
        return false;
    }
    return manager->is_slink(node);
}

bool BSL::is_alink(Node *node) {
    BSLManager *manager = BSLManager::get_singleton();
    if (manager == nullptr) {
        return false;
    }
    return manager->is_alink(node);
}

void BSL::flush_sdel() {
    BSLManager *manager = BSLManager::get_singleton();
    if (manager != nullptr) {
        manager->flush_sdel();
    }
}
