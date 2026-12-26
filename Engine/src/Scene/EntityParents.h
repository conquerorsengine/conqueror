#pragma once

#include <entt/entt.hpp>
#include <vector>

namespace Conqueror
{
    // Child -> parent, looked up by the child's number instead of a hash: Scene::IsEntityActive walks up the parents of every object several times per frame.
    // The whole ID is compared, so a new object with a deleted one's number does not get its parent. Reading from several threads is fine while nobody writes
    class EntityParents
    {
    public:
        // nullptr: no parent
        const entt::entity* Find(entt::entity child) const
        {
            const size_t at = (size_t)entt::to_entity(child);
            return at < m_Links.size() && m_Links[at].Child == child ? &m_Links[at].Parent : nullptr;
        }
        void Set(entt::entity child, entt::entity parent)
        {
            if (child == entt::null)
                return;
            const size_t at = (size_t)entt::to_entity(child);
            if (at >= m_Links.size())
                m_Links.resize(at + 1);
            m_Links[at] = { child, parent };
        }
        void Remove(entt::entity child)
        {
            if (Find(child))
                m_Links[(size_t)entt::to_entity(child)] = {};
        }
        void Clear() { m_Links.clear(); }

    private:
        struct Link
        {
            entt::entity Child = entt::null, Parent = entt::null;
        };
        std::vector<Link> m_Links;
    };
}
