#pragma once

#include "Scene/Entity.h"

// Registers a native script class with the engine: the Native Script component compiles the .cpp file itself and calls this factory.
//   class Spinner : public Conqueror::ScriptableEntity { void OnUpdate(float dt) override { ... } };
//   CQ_NATIVE_SCRIPT(Spinner)
#if defined(_WIN32)
    #define CQ_SCRIPT_EXPORT extern "C" __declspec(dllexport)
#else
    #define CQ_SCRIPT_EXPORT extern "C" __attribute__((visibility("default")))
#endif
#define CQ_NATIVE_SCRIPT(ClassName) \
    CQ_SCRIPT_EXPORT ::Conqueror::ScriptableEntity* Create##ClassName() { return new ClassName(); }

namespace Conqueror
{
    // Base class user scripts derive from
    class CQ_API ScriptableEntity
    {
    public:
        virtual ~ScriptableEntity() = default;

        // Lifecycle functions
        virtual void OnCreate() {}
        virtual void OnDestroy() {}
        virtual void OnUpdate(float /*deltaTime*/) {}

        // Component access helpers
        template<typename T>
        T& GetComponent()
        {
            return m_Entity.GetComponent<T>();
        }

        template<typename T>
        bool HasComponent()
        {
            return m_Entity.HasComponent<T>();
        }

        template<typename T, typename... Args>
        T& AddComponent(Args&&... args)
        {
            return m_Entity.AddComponent<T>(std::forward<Args>(args)...);
        }

        template<typename T>
        void RemoveComponent()
        {
            m_Entity.RemoveComponent<T>();
        }

        Entity GetEntity() { return m_Entity; }

    protected:
        Entity m_Entity;
        friend class Scene;
    };
}
