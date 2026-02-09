#pragma once

#include "Entity.h"
#include <memory>
#include <unordered_map>
#include <vector>

class EntityManager {
public:
    EntityManager() : m_nextEntityID(1) {}

    ~EntityManager() = default;

    // Create a new entity
    Entity* createEntity(const std::string& name = "Entity") {
        EntityID id = m_nextEntityID++;
        auto entity = std::make_unique<Entity>(id, name);
        Entity* ptr = entity.get();
        m_entities[id] = std::move(entity);
        return ptr;
    }

    // Get entity by ID
    Entity* getEntity(EntityID id) {
        auto it = m_entities.find(id);
        if (it != m_entities.end()) {
            return it->second.get();
        }
        return nullptr;
    }

    // Destroy entity
    void destroyEntity(EntityID id) {
        m_entitiesToDestroy.push_back(id);
    }

    // Process deferred deletions
    void update() {
        for (EntityID id : m_entitiesToDestroy) {
            m_entities.erase(id);
        }
        m_entitiesToDestroy.clear();
    }

    // Get all entities
    const std::unordered_map<EntityID, std::unique_ptr<Entity>>& getEntities() const {
        return m_entities;
    }

    // Clear all entities
    void clear() {
        m_entities.clear();
        m_entitiesToDestroy.clear();
    }

private:
    EntityID m_nextEntityID;
    std::unordered_map<EntityID, std::unique_ptr<Entity>> m_entities;
    std::vector<EntityID> m_entitiesToDestroy;
};