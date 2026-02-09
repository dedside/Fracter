#pragma once

#include <cstdint>
#include <string>

using EntityID = uint64_t;

class Entity {
public:
    Entity(EntityID id, const std::string& name = "Entity")
        : m_id(id), m_name(name), m_active(true) {}

    virtual ~Entity() = default;

    EntityID getID() const { return m_id; }
    const std::string& getName() const { return m_name; }
    void setName(const std::string& name) { m_name = name; }

    bool isActive() const { return m_active; }
    void setActive(bool active) { m_active = active; }

private:
    EntityID m_id;
    std::string m_name;
    bool m_active;
};