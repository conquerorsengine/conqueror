#include "Core/Audio/AudioRandomContainer.h"
#include "Core/Audio/InteractiveMusic.h"
#include "UI/UIControls.h"
#include "Core/Localization/Localization.h"
#include "Scene/MeshRendererMaterial.h"
#include "Renderer/Utilities/Renderer3D/Material.h"
#include "CQSNativeBridge.h"
#include "CQSValue.h"
#include "Scripting/NativeRegistry.h"
#include "Scripting/ScriptContext.h"
#include "Scripting/ScriptRuntime.h"
#include "Scene/Scene.h"
#include "Scene/Entity.h"
#include "Scene/Components.h"
#include "Scene/ComponentRegistry.h"
#include "UI/UISystem.h"
#include "Scene/PlayerInput.h"
#include "Core/Input/InputActionRuntime.h"
#include "Scripting/DataAssets.h"
#include "Scene/RigConstraints.h"
#include "AISystem/Navigation/NavAgents.h"
#include "AISystem/Navigation/NavMesh.h"
#include "AISystem/Navigation/Navigation2D.h"
#include "Scene/VideoPlayer.h"
#include "Renderer/Utilities/Renderer3D/Mesh.h"
#include "Particles/ParticleSystem.h"
#include "Core/PhysicsSystem/Physics3D/PhysicsWorld3D.h"
#include "Core/Serialization/SceneSerializer.h"
#include "Core/Utils/PlayerPrefs.h"
#include "Renderer/TextureStreaming.h"
#include "Core/Utils/Platform.h"
#include "Core/Input/InputGlyphs.h"
#include "Core/Project/Project.h"
#include "Core/Audio/AudioOneShots.h"
#include "Core/Audio/AudioSource.h"
#include "Core/Audio/AudioMixer.h"
#include "Core/Math/CurveAsset.h"
#include "XR/OpenXR.h"
#include "XR/ARCore.h"
#include "Scripting/Visual/VisualGraph.h"
#include "CQSEngine.h"
#include "CQSVM.h"

#include <algorithm>
#include <cmath>
#include <filesystem>

// The game UI (UI canvas elements), particle systems, messaging between scripts and persistent player preferences
// (PlayerPrefs). The target argument: an entity ID (number), an entity name (text) or -1/null (the script's own entity).
namespace Conqueror::CQS
{
    namespace
    {
        Scene* ActiveScene() { return ScriptContext::GetActiveScene(); }

        Entity EntityFromId(int64_t id)
        {
            Scene* scene = ActiveScene();
            if (!scene || id < 0 || id >= (int64_t)ScriptContext::NullEntity)
                return {};
            entt::entity h = (entt::entity)(uint32_t)id;
            return scene->m_Registry.valid(h) ? Entity{ h, scene } : Entity{};
        }

        Entity Current()
        {
            uint32_t id = ScriptContext::GetCurrentEntity();
            return id == ScriptContext::NullEntity ? Entity{} : EntityFromId(id);
        }

        Entity FindByName(const std::string& name)
        {
            Scene* scene = ActiveScene();
            if (!scene || name.empty())
                return {};
            auto view = scene->m_Registry.view<TagComponent>();
            for (auto e : view)
                if (view.get<TagComponent>(e).Tag == name)
                    return Entity{ e, scene };
            return {};
        }

        Entity Target(const Value& v)
        {
            if (v.IsNumber())
            {
                const double id = v.ToNumber();
                return id < 0 ? Current() : EntityFromId((int64_t)id);
            }
            if (v.IsString())
                return FindByName(v.AsString()->Value);
            if (v.IsNull())
                return Current();
            return {};
        }

        Entity TargetArg(int argc, Value* args, int i = 0) { return i < argc ? Target(args[i]) : Current(); }

        float Num(int argc, Value* args, int i, float def = 0.0f)
        {
            return i < argc && args[i].IsNumber() ? (float)args[i].ToNumber() : def;
        }

        bool Truthy(const Value& v) { return v.IsBool() ? v.AsBool() : v.IsNumber() ? v.ToNumber() != 0.0 : !v.IsNull(); }

        std::string Text(const Value& v) { return v.IsString() ? v.AsString()->Value : v.IsNull() ? std::string() : v.ToString(); }

        // (r, g, b, a = 1) or {r, g, b, a} / {x, y, z, w} / [r, g, b, a]
        glm::vec4 ReadColor(int argc, Value* args, int i)
        {
            glm::vec4 c{ 1.0f };
            if (i < argc && args[i].IsMap())
            {
                auto& m = args[i].AsMap()->Entries;
                const char* rgba[4] = { "r", "g", "b", "a" };
                const char* xyzw[4] = { "x", "y", "z", "w" };
                for (int k = 0; k < 4; ++k)
                {
                    auto it = m.find(rgba[k]);
                    if (it == m.end()) it = m.find(xyzw[k]);
                    if (it != m.end()) c[k] = (float)it->second.ToNumber();
                }
                return c;
            }
            if (i < argc && args[i].IsList())
            {
                auto& l = args[i].AsList()->Elements;
                for (int k = 0; k < 4 && k < (int)l.size(); ++k)
                    c[k] = (float)l[(size_t)k].ToNumber();
                return c;
            }
            return { Num(argc, args, i, 1.0f), Num(argc, args, i + 1, 1.0f), Num(argc, args, i + 2, 1.0f), Num(argc, args, i + 3, 1.0f) };
        }

        Value Vec2(const glm::vec2& v)
        {
            auto* m = new CQSMapObject();
            m->Entries["x"] = Value::MakeFloat(v.x);
            m->Entries["y"] = Value::MakeFloat(v.y);
            return Value::MakeObject(m);
        }

        Value Vec3(const glm::vec3& v)
        {
            auto* m = new CQSMapObject();
            m->Entries["x"] = Value::MakeFloat(v.x);
            m->Entries["y"] = Value::MakeFloat(v.y);
            m->Entries["z"] = Value::MakeFloat(v.z);
            return Value::MakeObject(m);
        }

        // Itself or a child element (like a button label)
        template<typename T>
        T* SelfOrChild(Entity e, int depth = 0)
        {
            if (!e)
                return nullptr;
            if (e.HasComponent<T>())
                return &e.GetComponent<T>();
            if (depth >= 4)
                return nullptr;
            for (Entity c : e.GetChildren())
                if (T* t = SelfOrChild<T>(c, depth + 1))
                    return t;
            return nullptr;
        }

        template<typename T>
        T* Get(Entity e) { return e && e.HasComponent<T>() ? &e.GetComponent<T>() : nullptr; }

        UISelectableState* Selectable(Entity e)
        {
            if (auto* b = Get<UIButtonComponent>(e)) return &b->Selectable;
            if (auto* t = Get<UIToggleComponent>(e)) return &t->Selectable;
            if (auto* s = Get<UISliderComponent>(e)) return &s->Selectable;
            if (auto* f = Get<UIInputFieldComponent>(e)) return &f->Selectable;
            if (auto* d = Get<UIDropdownComponent>(e)) return &d->Selectable;
            if (auto* sb = Get<UIScrollbarComponent>(e)) return &sb->Selectable;
            return nullptr;
        }

        int CodepointCount(const std::string& s)
        {
            int n = 0;
            for (unsigned char c : s)
                n += (c & 0xC0) != 0x80;
            return n;
        }

        const std::string& NameOf(Entity e)
        {
            static const std::string empty;
            return e && e.HasComponent<TagComponent>() ? e.GetComponent<TagComponent>().Tag : empty;
        }

        // Does the event match the target: ID -> the source entity, text -> the event name or the
        // source name
        bool EventMatches(const UIEvent& ev, const Value& target)
        {
            if (target.IsString())
            {
                const std::string& name = target.AsString()->Value;
                return ev.Name == name || (ev.Source && NameOf(ev.Source) == name);
            }
            Entity e = Target(target);
            return e && ev.Source && (uint32_t)ev.Source == (uint32_t)e;
        }

        // The entity's live script instances (except those deleted this frame)
        std::vector<std::pair<Scripting::ScriptRuntime*, void*>> ScriptsOf(Entity e)
        {
            std::vector<std::pair<Scripting::ScriptRuntime*, void*>> out;
            if (!e || !e.HasComponent<ConquerorScriptComponent>())
                return out;
            for (auto& s : e.GetComponent<ConquerorScriptComponent>().Scripts)
                if (s.Instance && s.Runtime && !Scripting::ScriptRuntimes::IsRetired(s.Instance))
                    out.emplace_back(static_cast<Scripting::ScriptRuntime*>(s.Runtime), s.Instance);
            return out;
        }

        // A script not instantiated yet (Instantiate / AddScript in the same frame): is the field declared,
        // what is its default?
        bool PendingScriptField(const ConquerorScriptData& script, const std::string& field, Scripting::ScriptValue* defaultValue)
        {
            auto* runtime = Scripting::ScriptRuntimes::ForPath(script.ScriptPath);
            if (!runtime || !runtime->IsAvailable())
                return false;
            std::string path = script.ScriptPath;
            if (std::filesystem::path(path).is_relative())
            {
                std::error_code ec;
                const auto absolute = Project::GetActiveProjectDirectory() / path;
                if (!Project::GetActiveProjectDirectory().empty() && std::filesystem::exists(absolute, ec))
                    path = absolute.string();
            }
            if (!runtime->LoadScript(path, nullptr))
                return false;
            const std::string className = script.ClassName.empty() ? runtime->GetDefaultClass(path) : script.ClassName;
            std::vector<Scripting::ScriptFieldInfo> fields;
            if (!runtime->GetFields(path, className, fields, nullptr))
                return false;
            for (const auto& f : fields)
                if (f.Name == field)
                {
                    if (defaultValue) *defaultValue = f.HasDefault ? f.Default : Scripting::ScriptValue();
                    return true;
                }
            return false;
        }

        // A call to the instances that have the method; the arguments are copied (a nested call can
        // grow the VM stack)
        int SendTo(const std::vector<std::pair<Scripting::ScriptRuntime*, void*>>& targets, const std::string& method, std::vector<Value> args)
        {
            int handled = 0;
            for (auto& [runtime, instance] : targets)
            {
                if (Scripting::ScriptRuntimes::IsRetired(instance) || !runtime->HasMethod(instance, method))
                    continue;
                runtime->Invoke(instance, method, args.empty() ? nullptr : args.data(), (int)args.size());
                ++handled;
            }
            return handled;
        }

        ParticleSystemComponent* Particles(Entity e) { return Get<ParticleSystemComponent>(e); }

        // The visual script variable scopes (Unity Object / Scene / Application): in the VM global dictionary (a GC root; reset
        // when the VM is rebuilt at game start: the Application variables live for the whole game)
        CQSMapObject* VisualVariableStore(const std::string& scope)
        {
            CQSVM* vm = CQSEngine::GetVM();
            if (!vm)
                return nullptr;
            Value root;
            if (!vm->GetGlobal("__vs_vars", root) || !root.IsMap())
            {
                root = Value::MakeObject(new CQSMapObject());
                vm->DefineGlobal("__vs_vars", root);
            }
            const std::string key = scope == "object" ? "o" + std::to_string(ScriptContext::GetCurrentEntity())
                                  : scope == "scene" ? "s" + std::to_string((uintptr_t)ActiveScene())
                                                     : std::string("a");
            auto& entries = root.AsMap()->Entries;
            auto it = entries.find(key);
            if (it != entries.end() && it->second.IsMap())
                return it->second.AsMap();
            Value m = Value::MakeObject(new CQSMapObject());
            entries[key] = m;
            return m.AsMap();
        }

        // The Saved scope: a type-tagged text in the PlayerPrefs "VS.<name>" key (b:, n:, s:, z:, j:
        // JSON)
        void StoreSavedVariable(const std::string& name, const Value& v)
        {
            std::string enc;
            if (v.IsBool()) enc = std::string("b:") + (v.AsBool() ? "1" : "0");
            else if (v.IsNumber())
            {
                char buf[64];
                std::snprintf(buf, sizeof(buf), "n:%.17g", v.ToNumber());
                enc = buf;
            }
            else if (v.IsString()) enc = "s:" + v.AsString()->Value;
            else if (v.IsNull()) enc = "z:";
            else if (const auto* fn = Scripting::NativeRegistry::Get().Find("JSONStringify"))
            {
                Value arg = v;
                enc = "j:" + Text(fn->Function(1, &arg));
            }
            PlayerPrefs::SetString("VS." + name, enc);
        }

        Value LoadSavedVariable(const std::string& name, const Value& def)
        {
            const std::string key = "VS." + name;
            if (!PlayerPrefs::HasKey(key))
                return def;
            const std::string enc = PlayerPrefs::GetString(key);
            if (enc.size() < 2 || enc[1] != ':')
                return def;
            const std::string body = enc.substr(2);
            switch (enc[0])
            {
                case 'b': return Value::MakeBool(body == "1");
                case 'n': return Value::MakeFloat(std::strtod(body.c_str(), nullptr));
                case 's': return Value::MakeString(body);
                case 'z': return Value::MakeNull();
                case 'j':
                    if (const auto* fn = Scripting::NativeRegistry::Get().Find("JSONParse"))
                    {
                        Value arg = Value::MakeString(body);
                        return fn->Function(1, &arg);
                    }
                    break;
            }
            return def;
        }

        const glm::mat4& WorldOf(Entity e) { return e.GetComponent<TransformComponent>().WorldTransform; }
    }

    void RegisterUINatives(Scripting::NativeRegistry* vm)
    {
        // ================================================================ UI
        vm->DefineNative("UISetText", [](int argc, Value* args) -> Value {
            if (argc < 2) return Value::MakeBool(false);
            Entity e = Target(args[0]);
            if (!e) return Value::MakeBool(false);
            const std::string text = Text(args[1]);
            if (auto* t = Get<UITextComponent>(e)) { t->Text = text; return Value::MakeBool(true); }
            if (auto* in = Get<UIInputFieldComponent>(e)) { in->Text = text; in->Caret = CodepointCount(text); return Value::MakeBool(true); }
            if (auto* tr = Get<TextRendererComponent>(e)) { tr->Text = text; return Value::MakeBool(true); }
            if (auto* t = SelfOrChild<UITextComponent>(e)) { t->Text = text; return Value::MakeBool(true); }
            return Value::MakeBool(false);
        }, 2);
        vm->DefineNative("UIGetText", [](int argc, Value* args) -> Value {
            Entity e = TargetArg(argc, args);
            if (auto* t = Get<UITextComponent>(e)) return Value::MakeString(t->Text);
            if (auto* in = Get<UIInputFieldComponent>(e)) return Value::MakeString(in->Text);
            if (auto* tr = Get<TextRendererComponent>(e)) return Value::MakeString(tr->Text);
            if (auto* d = Get<UIDropdownComponent>(e))
                return Value::MakeString(d->Value >= 0 && d->Value < (int)d->Options.size() ? d->Options[(size_t)d->Value] : std::string());
            if (auto* t = SelfOrChild<UITextComponent>(e)) return Value::MakeString(t->Text);
            return Value::MakeString("");
        }, -1);
        vm->DefineNative("UISetColor", [](int argc, Value* args) -> Value {
            Entity e = TargetArg(argc, args);
            if (!e || argc < 2) return Value::MakeBool(false);
            const glm::vec4 c = ReadColor(argc, args, 1);
            if (auto* img = Get<UIImageComponent>(e)) { img->Color = c; return Value::MakeBool(true); }
            if (auto* t = Get<UITextComponent>(e)) { t->Color = c; return Value::MakeBool(true); }
            if (auto* sr = Get<SpriteRendererComponent>(e)) { sr->Color = c; return Value::MakeBool(true); }
            if (auto* tr = Get<TextRendererComponent>(e)) { tr->Color = c; return Value::MakeBool(true); }
            return Value::MakeBool(false);
        }, -1);
        vm->DefineNative("UISetTextColor", [](int argc, Value* args) -> Value {
            auto* t = argc >= 2 ? SelfOrChild<UITextComponent>(Target(args[0])) : nullptr;
            if (!t) return Value::MakeBool(false);
            t->Color = ReadColor(argc, args, 1);
            return Value::MakeBool(true);
        }, -1);
        vm->DefineNative("UISetFontSize", [](int argc, Value* args) -> Value {
            Entity e = argc >= 2 ? Target(args[0]) : Entity{};
            const float size = std::max(1.0f, Num(argc, args, 1, 32.0f));
            if (auto* in = Get<UIInputFieldComponent>(e)) { in->FontSize = size; return Value::MakeBool(true); }
            if (auto* t = SelfOrChild<UITextComponent>(e)) { t->FontSize = size; return Value::MakeBool(true); }
            return Value::MakeBool(false);
        }, 2);
        vm->DefineNative("UISetVisible", [](int argc, Value* args) -> Value {
            Entity e = argc >= 2 ? Target(args[0]) : Entity{};
            if (!e) return Value::MakeBool(false);
            if (!e.HasComponent<ActiveComponent>()) e.AddComponent<ActiveComponent>();
            e.GetComponent<ActiveComponent>().Active = Truthy(args[1]);
            if (Scene* scene = ActiveScene())
                if (PhysicsWorld3D* w = scene->GetPhysicsWorld3D())
                    w->MarkDirty(e);
            return Value::MakeBool(true);
        }, 2);
        vm->DefineNative("UIIsVisible", [](int argc, Value* args) -> Value {
            Entity e = TargetArg(argc, args);
            Scene* scene = ActiveScene();
            return Value::MakeBool(e && scene && scene->IsEntityActive((entt::entity)e));
        }, -1);
        vm->DefineNative("UISetFill", [](int argc, Value* args) -> Value {
            auto* img = argc >= 2 ? Get<UIImageComponent>(Target(args[0])) : nullptr;
            if (!img) return Value::MakeBool(false);
            img->FillAmount = std::clamp(Num(argc, args, 1, 1.0f), 0.0f, 1.0f);
            if (img->Type == UIImageType::Simple)
                img->Type = UIImageType::Filled;
            return Value::MakeBool(true);
        }, 2);
        vm->DefineNative("UIGetFill", [](int argc, Value* args) -> Value {
            auto* img = Get<UIImageComponent>(TargetArg(argc, args));
            return Value::MakeFloat(img ? img->FillAmount : 0.0f);
        }, -1);
        vm->DefineNative("UISetImage", [](int argc, Value* args) -> Value {
            Entity e = argc >= 2 ? Target(args[0]) : Entity{};
            const std::string path = argc >= 2 ? Text(args[1]) : std::string();
            const std::string resolved = path.empty() ? std::string() : SceneSerializer::ResolveAssetPath(path);
            if (auto* img = Get<UIImageComponent>(e)) { img->TexturePath = resolved; return Value::MakeBool(true); }
            if (auto* raw = Get<UIRawImageComponent>(e)) { raw->TexturePath = resolved; return Value::MakeBool(true); }
            return Value::MakeBool(false);
        }, 2);
        // UISetUVRect(target, x, y, w, h): the Raw Image's texture rectangle (an atlas / a scrolling
        // background)
        vm->DefineNative("UISetUVRect", [](int argc, Value* args) -> Value {
            auto* raw = argc >= 5 ? Get<UIRawImageComponent>(Target(args[0])) : nullptr;
            if (!raw) return Value::MakeBool(false);
            raw->UVRect = { Num(argc, args, 1), Num(argc, args, 2), Num(argc, args, 3, 1.0f), Num(argc, args, 4, 1.0f) };
            return Value::MakeBool(true);
        }, 5);
        // UISetAlpha(target, alpha): the Canvas Group transparency (added if missing) — the whole
        // subtree fades
        vm->DefineNative("UISetAlpha", [](int argc, Value* args) -> Value {
            Entity e = argc >= 2 ? Target(args[0]) : Entity{};
            if (!e || !e.HasComponent<RectTransformComponent>()) return Value::MakeBool(false);
            auto& group = e.HasComponent<UICanvasGroupComponent>() ? e.GetComponent<UICanvasGroupComponent>() : e.AddComponent<UICanvasGroupComponent>();
            group.Alpha = std::clamp(Num(argc, args, 1, 1.0f), 0.0f, 1.0f);
            return Value::MakeBool(true);
        }, 2);
        vm->DefineNative("UIGetAlpha", [](int argc, Value* args) -> Value {
            auto* group = Get<UICanvasGroupComponent>(TargetArg(argc, args));
            return Value::MakeFloat(group ? group->Alpha : 1.0f);
        }, -1);
        // UISetGroupInteractable(target, on): turn the interaction of the whole subtree on / off with
        // a Canvas Group
        vm->DefineNative("UISetGroupInteractable", [](int argc, Value* args) -> Value {
            Entity e = argc >= 2 ? Target(args[0]) : Entity{};
            if (!e || !e.HasComponent<RectTransformComponent>()) return Value::MakeBool(false);
            auto& group = e.HasComponent<UICanvasGroupComponent>() ? e.GetComponent<UICanvasGroupComponent>() : e.AddComponent<UICanvasGroupComponent>();
            group.Interactable = Truthy(args[1]);
            group.BlocksRaycasts = group.Interactable || group.BlocksRaycasts;
            return Value::MakeBool(true);
        }, 2);
        // The element selected in keyboard / gamepad navigation
        vm->DefineNative("UISetSelected", [](int argc, Value* args) -> Value {
            Scene* scene = ActiveScene();
            if (!scene) return Value::MakeBool(false);
            Entity e = argc >= 1 && !args[0].IsNull() ? Target(args[0]) : Entity{};
            UISystem::SetSelected(*scene, e);
            return Value::MakeBool(true);
        }, -1);
        vm->DefineNative("UIGetSelected", [](int, Value*) -> Value {
            Scene* scene = ActiveScene();
            Entity e = scene ? UISystem::GetSelected(*scene) : Entity{};
            return e ? Value::MakeInt((int64_t)(uint32_t)e) : Value::MakeInt(-1);
        }, 0);
        vm->DefineNative("UISetValue", [](int argc, Value* args) -> Value {
            Entity e = argc >= 2 ? Target(args[0]) : Entity{};
            if (auto* s = Get<UISliderComponent>(e))
            {
                float lo = std::min(s->MinValue, s->MaxValue), hi = std::max(s->MinValue, s->MaxValue);
                float v = std::clamp(Num(argc, args, 1, s->Value), lo, hi);
                s->Value = s->WholeNumbers ? std::round(v) : v;
                return Value::MakeBool(true);
            }
            if (auto* t = Get<UIToggleComponent>(e)) { t->IsOn = Truthy(args[1]); return Value::MakeBool(true); }
            if (auto* d = Get<UIDropdownComponent>(e))
            {
                d->Value = d->Options.empty() ? 0 : std::clamp((int)Num(argc, args, 1, 0.0f), 0, (int)d->Options.size() - 1);
                return Value::MakeBool(true);
            }
            if (auto* sc = Get<UIScrollRectComponent>(e)) { sc->NormalizedPosition.y = std::clamp(Num(argc, args, 1, 1.0f), 0.0f, 1.0f); return Value::MakeBool(true); }
            if (auto* sb = Get<UIScrollbarComponent>(e)) { sb->Value = std::clamp(Num(argc, args, 1, 0.0f), 0.0f, 1.0f); return Value::MakeBool(true); }
            return Value::MakeBool(false);
        }, 2);
        vm->DefineNative("UIGetValue", [](int argc, Value* args) -> Value {
            Entity e = TargetArg(argc, args);
            if (auto* s = Get<UISliderComponent>(e)) return Value::MakeFloat(s->Value);
            if (auto* t = Get<UIToggleComponent>(e)) return Value::MakeBool(t->IsOn);
            if (auto* d = Get<UIDropdownComponent>(e)) return Value::MakeInt(d->Value);
            if (auto* sc = Get<UIScrollRectComponent>(e)) return Value::MakeFloat(sc->NormalizedPosition.y);
            if (auto* sb = Get<UIScrollbarComponent>(e)) return Value::MakeFloat(sb->Value);
            return Value::MakeNull();
        }, -1);
        vm->DefineNative("UISetDropdownOptions", [](int argc, Value* args) -> Value {
            auto* d = argc >= 2 ? Get<UIDropdownComponent>(Target(args[0])) : nullptr;
            if (!d || !args[1].IsList()) return Value::MakeBool(false);
            d->Options.clear();
            for (const Value& v : args[1].AsList()->Elements)
                d->Options.push_back(Text(v));
            d->Value = d->Options.empty() ? 0 : std::clamp(d->Value, 0, (int)d->Options.size() - 1);
            return Value::MakeBool(true);
        }, 2);
        vm->DefineNative("UISetInteractable", [](int argc, Value* args) -> Value {
            UISelectableState* s = argc >= 2 ? Selectable(Target(args[0])) : nullptr;
            if (!s) return Value::MakeBool(false);
            s->Interactable = Truthy(args[1]);
            return Value::MakeBool(true);
        }, 2);
        vm->DefineNative("UIIsInteractable", [](int argc, Value* args) -> Value {
            UISelectableState* s = Selectable(TargetArg(argc, args));
            return Value::MakeBool(s && s->Interactable);
        }, -1);
        vm->DefineNative("UIIsHovered", [](int argc, Value* args) -> Value {
            UISelectableState* s = Selectable(TargetArg(argc, args));
            return Value::MakeBool(s && s->Hovered);
        }, -1);
        vm->DefineNative("UISetPosition", [](int argc, Value* args) -> Value {
            auto* rt = argc >= 3 ? Get<RectTransformComponent>(Target(args[0])) : nullptr;
            if (!rt) return Value::MakeBool(false);
            rt->AnchoredPosition = { Num(argc, args, 1), Num(argc, args, 2) };
            return Value::MakeBool(true);
        }, 3);
        vm->DefineNative("UIGetPosition", [](int argc, Value* args) -> Value {
            auto* rt = Get<RectTransformComponent>(TargetArg(argc, args));
            return rt ? Vec2(rt->AnchoredPosition) : Value::MakeNull();
        }, -1);
        vm->DefineNative("UISetSize", [](int argc, Value* args) -> Value {
            auto* rt = argc >= 3 ? Get<RectTransformComponent>(Target(args[0])) : nullptr;
            if (!rt) return Value::MakeBool(false);
            rt->SizeDelta = { Num(argc, args, 1), Num(argc, args, 2) };
            return Value::MakeBool(true);
        }, 3);
        vm->DefineNative("UIGetSize", [](int argc, Value* args) -> Value {
            auto* rt = Get<RectTransformComponent>(TargetArg(argc, args));
            if (!rt) return Value::MakeNull();
            // The computed rectangle (the real size for elements stretching with anchors); SizeDelta if
            // not there yet
            glm::vec2 size(rt->ComputedRect.z, rt->ComputedRect.w);
            return Vec2(size.x > 0.0f || size.y > 0.0f ? size : rt->SizeDelta);
        }, -1);
        vm->DefineNative("UISetScale", [](int argc, Value* args) -> Value {
            auto* rt = argc >= 2 ? Get<RectTransformComponent>(Target(args[0])) : nullptr;
            if (!rt) return Value::MakeBool(false);
            const float sx = Num(argc, args, 1, 1.0f);
            rt->Scale = { sx, Num(argc, args, 2, sx) };
            return Value::MakeBool(true);
        }, -1);
        vm->DefineNative("UISetRotation", [](int argc, Value* args) -> Value {
            auto* rt = argc >= 2 ? Get<RectTransformComponent>(Target(args[0])) : nullptr;
            if (!rt) return Value::MakeBool(false);
            rt->Rotation = Num(argc, args, 1);
            return Value::MakeBool(true);
        }, 2);
        vm->DefineNative("UIWasClicked", [](int argc, Value* args) -> Value {
            if (argc < 1) return Value::MakeBool(false);
            for (const UIEvent& ev : UISystem::GetEvents())
                if (ev.Type == "Click" && EventMatches(ev, args[0]))
                    return Value::MakeBool(true);
            return Value::MakeBool(false);
        }, 1);
        vm->DefineNative("UIValueChanged", [](int argc, Value* args) -> Value {
            if (argc < 1) return Value::MakeBool(false);
            for (const UIEvent& ev : UISystem::GetEvents())
                if ((ev.Type == "ValueChanged" || ev.Type == "Submit") && EventMatches(ev, args[0]))
                    return Value::MakeBool(true);
            return Value::MakeBool(false);
        }, 1);
        vm->DefineNative("UIGetEvents", [](int, Value*) -> Value {
            auto* list = new CQSListObject();
            for (const UIEvent& ev : UISystem::GetEvents())
            {
                auto* m = new CQSMapObject();
                m->Entries["name"] = Value::MakeString(ev.Name);
                m->Entries["type"] = Value::MakeString(ev.Type);
                m->Entries["entity"] = ev.Source ? Value::MakeInt((int64_t)(uint32_t)ev.Source) : Value::MakeInt(-1);
                m->Entries["value"] = Value::MakeFloat(ev.Value);
                list->Elements.push_back(Value::MakeObject(m));
            }
            return Value::MakeObject(list);
        }, 0);
        vm->DefineNative("UIIsPointerOver", [](int, Value*) -> Value {
            return Value::MakeBool(UISystem::IsPointerOverUI());
        }, 0);
        vm->DefineNative("UICreateCanvas", [](int argc, Value* args) -> Value {
            Scene* scene = ActiveScene();
            if (!scene) return Value::MakeNull();
            Entity c = UISystem::CreateCanvas(*scene, argc > 0 && args[0].IsString() ? args[0].AsString()->Value : std::string("Canvas"));
            return Value::MakeInt((int64_t)(uint32_t)c);
        }, -1);
        // UICreateElement(type, parent = the first canvas, name = "") -> id; type: Panel, Image, RawImage, Text, Button, Toggle, Slider, Scrollbar, InputField, Dropdown, ScrollView, LayoutGroup
        vm->DefineNative("UICreateElement", [](int argc, Value* args) -> Value {
            Scene* scene = ActiveScene();
            if (!scene || argc < 1 || !args[0].IsString()) return Value::MakeNull();
            Entity parent = argc > 1 && !args[1].IsNull() ? Target(args[1]) : Entity{};
            Entity e = UISystem::CreateElement(*scene, args[0].AsString()->Value, parent);
            if (!e) return Value::MakeNull();
            if (argc > 2 && args[2].IsString() && !args[2].AsString()->Value.empty())
                e.GetComponent<TagComponent>().Tag = args[2].AsString()->Value;
            return Value::MakeInt((int64_t)(uint32_t)e);
        }, -1);

        // ================================================================ Player Input (Unity Input System)
        // PlayerInputValue(target, "Jump") -> float, PlayerInputPressed / Released(target, "Jump") -> bool (this frame),
        // PlayerInputMove(target) -> {x, y}, PlayerInputLook(target) -> {x, y}, PlayerInputIndex(target) -> gamepad
        // One argument: the action name (the script's own entity); two arguments: (target, action)
        auto playerArgs = [](int argc, Value* args, std::string& action) -> PlayerInputComponent* {
            if (argc <= 0) return nullptr;
            action = Text(args[argc >= 2 ? 1 : 0]);
            return Get<PlayerInputComponent>(argc >= 2 ? Target(args[0]) : Current());
        };
        vm->DefineNative("PlayerInputValue", [playerArgs](int argc, Value* args) -> Value {
            std::string action;
            auto* p = playerArgs(argc, args, action);
            return Value::MakeFloat(p ? PlayerInputs::GetValue(*p, action) : 0.0f);
        }, -1);
        vm->DefineNative("PlayerInputPressed", [playerArgs](int argc, Value* args) -> Value {
            std::string action;
            auto* p = playerArgs(argc, args, action);
            return Value::MakeBool(p && PlayerInputs::WasPressed(*p, action));
        }, -1);
        vm->DefineNative("PlayerInputReleased", [playerArgs](int argc, Value* args) -> Value {
            std::string action;
            auto* p = playerArgs(argc, args, action);
            return Value::MakeBool(p && PlayerInputs::WasReleased(*p, action));
        }, -1);
        vm->DefineNative("PlayerInputMove", [](int argc, Value* args) -> Value {
            auto* p = Get<PlayerInputComponent>(TargetArg(argc, args));
            return Vec2(p ? p->Move : glm::vec2(0.0f));
        }, -1);
        vm->DefineNative("PlayerInputLook", [](int argc, Value* args) -> Value {
            auto* p = Get<PlayerInputComponent>(TargetArg(argc, args));
            return Vec2(p ? p->Look : glm::vec2(0.0f));
        }, -1);
        vm->DefineNative("PlayerInputIndex", [](int argc, Value* args) -> Value {
            auto* p = Get<PlayerInputComponent>(TargetArg(argc, args));
            return Value::MakeInt(p ? p->PlayerIndex : -1);
        }, -1);
        // With an Input Actions asset (Unity InputAction): ReadValue<Vector2>, phase, WasPerformedThisFrame
        // ...
        vm->DefineNative("PlayerInputVector", [playerArgs](int argc, Value* args) -> Value {
            std::string action;
            auto* p = playerArgs(argc, args, action);
            return Vec2(p ? PlayerInputs::GetVector(*p, action) : glm::vec2(0.0f));
        }, -1);
        vm->DefineNative("PlayerInputPhase", [playerArgs](int argc, Value* args) -> Value {
            std::string action;
            auto* p = playerArgs(argc, args, action);
            const auto* st = p ? PlayerInputs::FindState(*p, action) : nullptr;
            return Value::MakeString(st ? InputActionRuntime::PhaseName(st->Phase) : "Waiting");
        }, -1);
        vm->DefineNative("PlayerInputStarted", [playerArgs](int argc, Value* args) -> Value {
            std::string action;
            auto* p = playerArgs(argc, args, action);
            const auto* st = p ? PlayerInputs::FindState(*p, action) : nullptr;
            return Value::MakeBool(st && st->StartedThisFrame);
        }, -1);
        vm->DefineNative("PlayerInputPerformed", [playerArgs](int argc, Value* args) -> Value {
            std::string action;
            auto* p = playerArgs(argc, args, action);
            const auto* st = p ? PlayerInputs::FindState(*p, action) : nullptr;
            return Value::MakeBool(st && st->PerformedThisFrame);
        }, -1);
        vm->DefineNative("PlayerInputCanceled", [playerArgs](int argc, Value* args) -> Value {
            std::string action;
            auto* p = playerArgs(argc, args, action);
            const auto* st = p ? PlayerInputs::FindState(*p, action) : nullptr;
            return Value::MakeBool(st && st->CanceledThisFrame);
        }, -1);
        vm->DefineNative("PlayerInputSwitchMap", [playerArgs](int argc, Value* args) -> Value {
            std::string map;
            auto* p = playerArgs(argc, args, map);
            if (!p) return Value::MakeBool(false);
            PlayerInputs::SwitchMap(*p, map);
            return Value::MakeBool(true);
        }, -1);
        vm->DefineNative("PlayerInputSwitchScheme", [playerArgs](int argc, Value* args) -> Value {
            std::string scheme;
            auto* p = playerArgs(argc, args, scheme);
            if (!p) return Value::MakeBool(false);
            PlayerInputs::SwitchScheme(*p, scheme);
            return Value::MakeBool(true);
        }, -1);
        // ================================================================ Data Asset (Unity ScriptableObject)
        // LoadDataAsset("Assets/Data/Sword.cqdata") -> {field: value ...} (the class defaults + the values in the file)
        vm->DefineNative("LoadDataAsset", [](int argc, Value* args) -> Value {
            if (argc < 1 || !args[0].IsString()) return Value::MakeNull();
            std::vector<std::pair<std::string, Scripting::ScriptValue>> fields;
            if (!DataAssets::Resolve(args[0].AsString()->Value, fields)) return Value::MakeNull();
            auto* m = new CQSMapObject();
            for (const auto& [name, v] : fields)
                m->Entries[name] = Scripting::ScriptRuntimes::ToValue(v);
            return Value::MakeObject(m);
        }, 1);
        // DataAssetGet("Assets/Data/Sword.cqdata", "damage") -> value (null if missing)
        vm->DefineNative("DataAssetGet", [](int argc, Value* args) -> Value {
            if (argc < 2 || !args[0].IsString() || !args[1].IsString()) return Value::MakeNull();
            std::vector<std::pair<std::string, Scripting::ScriptValue>> fields;
            if (!DataAssets::Resolve(args[0].AsString()->Value, fields)) return Value::MakeNull();
            for (const auto& [name, v] : fields)
                if (name == args[1].AsString()->Value)
                    return Scripting::ScriptRuntimes::ToValue(v);
            return Value::MakeNull();
        }, 2);
        // ================================================================ Curve (Unreal Curve Float / Vector / Linear Color)
        // CurveEvaluate("Assets/Curves/Jump.cqcurve", t) -> number (Float), {x, y, z} (Vector), {r, g, b, a} (Color)
        vm->DefineNative("CurveEvaluate", [](int argc, Value* args) -> Value {
            if (argc < 2 || !args[0].IsString()) return Value::MakeNull();
            const CurveAsset* c = CurveAssets::Get(args[0].AsString()->Value);
            if (!c) return Value::MakeNull();
            const glm::vec4 v = c->Evaluate((float)args[1].ToNumber());
            if (c->Type == CurveType::Float) return Value::MakeFloat(v.x);
            if (c->Type == CurveType::Vector) return Vec3(glm::vec3(v));
            auto* m = new CQSMapObject();
            m->Entries["r"] = Value::MakeFloat(v.r);
            m->Entries["g"] = Value::MakeFloat(v.g);
            m->Entries["b"] = Value::MakeFloat(v.b);
            m->Entries["a"] = Value::MakeFloat(v.a);
            return Value::MakeObject(m);
        }, 2);
        // CurveTimeRange("...cqcurve") -> {x: the first key time, y: the last key time}
        vm->DefineNative("CurveTimeRange", [](int argc, Value* args) -> Value {
            if (argc < 1 || !args[0].IsString()) return Value::MakeNull();
            const CurveAsset* c = CurveAssets::Get(args[0].AsString()->Value);
            if (!c) return Value::MakeNull();
            float t0, t1, v0, v1;
            c->Range(t0, t1, v0, v1);
            return Vec2(glm::vec2(t0, t1));
        }, 1);
        // Project-wide Actions (Project Settings > Input): "Jump" or "Player/Jump"
        auto projectWide = [](int argc, Value* args) -> const InputActionState* {
            return argc >= 1 && args[0].IsString() ? InputActionRuntime::FindProjectWide(args[0].AsString()->Value) : nullptr;
        };
        vm->DefineNative("InputActionVector", [projectWide](int argc, Value* args) -> Value {
            const auto* st = projectWide(argc, args);
            return Vec2(st ? st->Value : glm::vec2(0.0f));
        }, 1);
        vm->DefineNative("InputActionPhase", [projectWide](int argc, Value* args) -> Value {
            const auto* st = projectWide(argc, args);
            return Value::MakeString(st ? InputActionRuntime::PhaseName(st->Phase) : "Waiting");
        }, 1);
        vm->DefineNative("InputActionPerformed", [projectWide](int argc, Value* args) -> Value {
            const auto* st = projectWide(argc, args);
            return Value::MakeBool(st && st->PerformedThisFrame);
        }, 1);
        vm->DefineNative("InputActionStarted", [projectWide](int argc, Value* args) -> Value {
            const auto* st = projectWide(argc, args);
            return Value::MakeBool(st && st->StartedThisFrame);
        }, 1);
        vm->DefineNative("InputActionCanceled", [projectWide](int argc, Value* args) -> Value {
            const auto* st = projectWide(argc, args);
            return Value::MakeBool(st && st->CanceledThisFrame);
        }, 1);
        // ================================================================ Cloth
        // ClothGetBounds([target]) -> {minX, minY, minZ, maxX, maxY, maxZ}: the cloth's world-space bounds
        vm->DefineNative("ClothGetBounds", [](int argc, Value* args) -> Value {
            Entity e = TargetArg(argc, args);
            auto* mr = Get<MeshRendererComponent>(e);
            if (!mr || !mr->CustomMesh) return Value::MakeNull();
            const glm::mat4& w = e.GetComponent<TransformComponent>().WorldTransform;
            glm::vec3 mn(1e30f), mx(-1e30f);
            for (const auto& v : mr->CustomMesh->GetVertices())
            {
                glm::vec3 p = glm::vec3(w * glm::vec4(v.Position, 1.0f));
                mn = glm::min(mn, p);
                mx = glm::max(mx, p);
            }
            auto* m = new CQSMapObject();
            m->Entries["minX"] = Value::MakeFloat(mn.x); m->Entries["minY"] = Value::MakeFloat(mn.y); m->Entries["minZ"] = Value::MakeFloat(mn.z);
            m->Entries["maxX"] = Value::MakeFloat(mx.x); m->Entries["maxY"] = Value::MakeFloat(mx.y); m->Entries["maxZ"] = Value::MakeFloat(mx.z);
            return Value::MakeObject(m);
        }, -1);

        // ================================================================ Video Player
        vm->DefineNative("VideoPlay", [](int argc, Value* args) -> Value {
            Scene* scene = ActiveScene(); Entity e = TargetArg(argc, args);
            if (scene && e) VideoPlayers::Play(*scene, (uint32_t)e);
            return Value::MakeNull();
        }, -1);
        vm->DefineNative("VideoPause", [](int argc, Value* args) -> Value {
            Scene* scene = ActiveScene(); Entity e = TargetArg(argc, args);
            if (scene && e) VideoPlayers::Pause(*scene, (uint32_t)e);
            return Value::MakeNull();
        }, -1);
        vm->DefineNative("VideoStop", [](int argc, Value* args) -> Value {
            Scene* scene = ActiveScene(); Entity e = TargetArg(argc, args);
            if (scene && e) VideoPlayers::Stop(*scene, (uint32_t)e);
            return Value::MakeNull();
        }, -1);
        // VideoSeek([target,] seconds)
        vm->DefineNative("VideoSeek", [](int argc, Value* args) -> Value {
            Scene* scene = ActiveScene();
            Entity e = argc >= 2 ? Target(args[0]) : Current();
            if (scene && e && argc >= 1) VideoPlayers::Seek(*scene, (uint32_t)e, Num(argc, args, argc >= 2 ? 1 : 0));
            return Value::MakeNull();
        }, -1);
        vm->DefineNative("VideoIsPlaying", [](int argc, Value* args) -> Value {
            auto* v = Get<VideoPlayerComponent>(TargetArg(argc, args));
            return Value::MakeBool(v && v->IsPlaying);
        }, -1);
        vm->DefineNative("VideoGetTime", [](int argc, Value* args) -> Value {
            auto* v = Get<VideoPlayerComponent>(TargetArg(argc, args));
            return Value::MakeFloat(v ? v->Time : 0.0f);
        }, -1);
        vm->DefineNative("VideoGetLength", [](int argc, Value* args) -> Value {
            auto* v = Get<VideoPlayerComponent>(TargetArg(argc, args));
            return Value::MakeFloat(v ? v->Length : 0.0f);
        }, -1);
        vm->DefineNative("VideoGetFrame", [](int argc, Value* args) -> Value {
            auto* v = Get<VideoPlayerComponent>(TargetArg(argc, args));
            return Value::MakeInt(v ? v->Frame : -1);
        }, -1);

        // ================================================================ Navigation (NavMesh) — targeted
        // versions
        vm->DefineNative("NavAgentSetDestination", [](int argc, Value* args) -> Value {
            Scene* scene = ActiveScene();
            Entity e = argc >= 4 ? Target(args[0]) : Entity{};
            if (!scene || !e) return Value::MakeBool(false);
            return Value::MakeBool(NavAgents::SetDestination(*scene, (uint32_t)e, { Num(argc, args, 1), Num(argc, args, 2), Num(argc, args, 3) }));
        }, 4);
        vm->DefineNative("NavResume", [](int argc, Value* args) -> Value {
            Scene* scene = ActiveScene();
            Entity e = TargetArg(argc, args);
            if (scene && e) NavAgents::Stop(*scene, (uint32_t)e, false);
            return Value::MakeNull();
        }, -1);
        // NavWarp([target,] x, y, z): teleport the agent to a point on the mesh
        vm->DefineNative("NavWarp", [](int argc, Value* args) -> Value {
            Scene* scene = ActiveScene();
            const int o = argc >= 4 ? 1 : 0;
            Entity e = argc >= 4 ? Target(args[0]) : Current();
            if (!scene || !e || argc < 3) return Value::MakeBool(false);
            NavAgents::Warp(*scene, (uint32_t)e, { Num(argc, args, o), Num(argc, args, o + 1), Num(argc, args, o + 2) });
            return Value::MakeBool(true);
        }, -1);
        vm->DefineNative("NavRemainingDistance", [](int argc, Value* args) -> Value {
            auto* a = Get<NavMeshAgentComponent>(TargetArg(argc, args));
            return Value::MakeFloat(a ? a->RemainingDistance : 0.0f);
        }, -1);
        vm->DefineNative("NavIsOnNavMesh", [](int argc, Value* args) -> Value {
            Scene* scene = ActiveScene();
            Entity e = TargetArg(argc, args);
            if (!scene || !e) return Value::MakeBool(false);
            glm::vec3 p;
            return Value::MakeBool(scene->GetNavMesh().SamplePosition(glm::vec3(e.GetComponent<TransformComponent>().WorldTransform[3]), 0.5f, p));
        }, -1);
        // NavSamplePosition(x, y, z, maxDistance = 2) -> {x, y, z} | null
        vm->DefineNative("NavSamplePosition", [](int argc, Value* args) -> Value {
            Scene* scene = ActiveScene();
            glm::vec3 p;
            if (!scene || argc < 3 || !scene->GetNavMesh().SamplePosition({ Num(argc, args, 0), Num(argc, args, 1), Num(argc, args, 2) }, Num(argc, args, 3, 2.0f), p))
                return Value::MakeNull();
            return Vec3(p);
        }, -1);
        // NavFindPath(x0, y0, z0, x1, y1, z1) -> [{x, y, z}, ...] (empty: no path)
        vm->DefineNative("NavFindPath", [](int argc, Value* args) -> Value {
            Scene* scene = ActiveScene();
            auto* list = new CQSListObject();
            std::vector<NavPathPoint> path;
            if (scene && argc >= 6 && scene->GetNavMesh().FindPath({ Num(argc, args, 0), Num(argc, args, 1), Num(argc, args, 2) }, { Num(argc, args, 3), Num(argc, args, 4), Num(argc, args, 5) }, path))
                for (auto& p : path)
                    list->Elements.push_back(Vec3(p.Position));
            return Value::MakeObject(list);
        }, 6);
        // NavRaycast(x0, y0, z0, x1, y1, z1) -> true: unobstructed; false: the hit point with
        // NavRaycastHit()
        vm->DefineNative("NavRaycast", [](int argc, Value* args) -> Value {
            Scene* scene = ActiveScene();
            if (!scene || argc < 6) return Value::MakeNull();
            glm::vec3 hit;
            bool clear = scene->GetNavMesh().Raycast({ Num(argc, args, 0), Num(argc, args, 1), Num(argc, args, 2) }, { Num(argc, args, 3), Num(argc, args, 4), Num(argc, args, 5) }, hit);
            auto* m = new CQSMapObject();
            m->Entries["clear"] = Value::MakeBool(clear);
            m->Entries["x"] = Value::MakeFloat(hit.x);
            m->Entries["y"] = Value::MakeFloat(hit.y);
            m->Entries["z"] = Value::MakeFloat(hit.z);
            return Value::MakeObject(m);
        }, 6);

        // ================================================================ 2D navigation (Godot NavigationAgent2D / NavigationServer2D)
        // NavAgent2DSetTarget([target,] x, y) -> bool: target_position in Godot
        vm->DefineNative("NavAgent2DSetTarget", [](int argc, Value* args) -> Value {
            Scene* scene = ActiveScene();
            const int o = argc >= 3 ? 1 : 0;
            Entity e = argc >= 3 ? Target(args[0]) : Current();
            if (!scene || !e || argc < 2) return Value::MakeBool(false);
            return Value::MakeBool(Navigation2D::SetTarget(*scene, (uint32_t)e, { Num(argc, args, o), Num(argc, args, o + 1) }));
        }, -1);
        vm->DefineNative("NavAgent2DIsFinished", [](int argc, Value* args) -> Value {
            auto* a = Get<NavigationAgent2DComponent>(TargetArg(argc, args));
            return Value::MakeBool(a ? a->Finished : true);
        }, -1);
        vm->DefineNative("NavAgent2DIsReachable", [](int argc, Value* args) -> Value {
            auto* a = Get<NavigationAgent2DComponent>(TargetArg(argc, args));
            return Value::MakeBool(a ? a->Reachable : false);
        }, -1);
        vm->DefineNative("NavAgent2DGetNextPosition", [](int argc, Value* args) -> Value {
            auto* a = Get<NavigationAgent2DComponent>(TargetArg(argc, args));
            return a ? Vec2(a->NextPathPosition) : Value::MakeNull();
        }, -1);
        vm->DefineNative("NavAgent2DGetVelocity", [](int argc, Value* args) -> Value {
            auto* a = Get<NavigationAgent2DComponent>(TargetArg(argc, args));
            return Vec2(a ? a->Velocity : glm::vec2(0.0f));
        }, -1);
        vm->DefineNative("NavAgent2DGetPathLength", [](int argc, Value* args) -> Value {
            auto* a = Get<NavigationAgent2DComponent>(TargetArg(argc, args));
            return Value::MakeFloat(a ? a->PathLength : 0.0f);
        }, -1);
        vm->DefineNative("NavAgent2DDistanceToTarget", [](int argc, Value* args) -> Value {
            Entity e = TargetArg(argc, args);
            auto* a = Get<NavigationAgent2DComponent>(e);
            if (!a) return Value::MakeFloat(0.0f);
            const glm::vec2 p = glm::vec2(e.GetComponent<TransformComponent>().WorldTransform[3]);
            return Value::MakeFloat(glm::length(a->TargetPosition - p));
        }, -1);
        vm->DefineNative("NavAgent2DGetPath", [](int argc, Value* args) -> Value {
            auto* a = Get<NavigationAgent2DComponent>(TargetArg(argc, args));
            auto* list = new CQSListObject();
            if (a)
                for (const auto& p : a->Path)
                    list->Elements.push_back(Vec2(p));
            return Value::MakeObject(list);
        }, -1);
        // Nav2DFindPath(x0, y0, x1, y1) -> [{x, y}] (empty: no path; to the nearest point if the target
        // cannot be reached)
        vm->DefineNative("Nav2DFindPath", [](int argc, Value* args) -> Value {
            Scene* scene = ActiveScene();
            auto* list = new CQSListObject();
            std::vector<glm::vec2> path;
            if (scene && argc >= 4 && Navigation2D::FindPath(*scene, { Num(argc, args, 0), Num(argc, args, 1) }, { Num(argc, args, 2), Num(argc, args, 3) }, path))
                for (const auto& p : path)
                    list->Elements.push_back(Vec2(p));
            return Value::MakeObject(list);
        }, 4);
        vm->DefineNative("Nav2DIsWalkable", [](int argc, Value* args) -> Value {
            Scene* scene = ActiveScene();
            return Value::MakeBool(scene && argc >= 2 && Navigation2D::IsWalkable(*scene, { Num(argc, args, 0), Num(argc, args, 1) }));
        }, 2);
        // Nav2DClosestPoint(x, y, maxDistance = 5) -> {x, y} | null
        vm->DefineNative("Nav2DClosestPoint", [](int argc, Value* args) -> Value {
            Scene* scene = ActiveScene();
            glm::vec2 out;
            if (!scene || argc < 2 || !Navigation2D::ClosestPoint(*scene, { Num(argc, args, 0), Num(argc, args, 1) }, out, Num(argc, args, 2, 5.0f)))
                return Value::MakeNull();
            return Vec2(out);
        }, -1);
        vm->DefineNative("Nav2DBake", [](int, Value*) -> Value {
            if (Scene* scene = ActiveScene()) Navigation2D::Bake(*scene);
            return Value::MakeNull();
        }, 0);

        // GetBonePosition(target, "LeftHand") -> {x, y, z}: the world position of a skinned model's bone (the last pose,
        // IK included)
        vm->DefineNative("GetBonePosition", [](int argc, Value* args) -> Value {
            Scene* scene = ActiveScene();
            Entity e = argc >= 2 ? Target(args[0]) : Entity{};
            glm::mat4 m;
            if (!scene || !e || !RigConstraints::GetBoneWorldTransform(*scene, (uint32_t)e, Text(args[1]), m))
                return Value::MakeNull();
            return Vec3(glm::vec3(m[3]));
        }, 2);
        // GetBoneLocalPosition(target, "hand_r") -> {x, y, z}: the bone's position in the model's own space (the last pose,
        // IK included). It is independent of the model's world transform: consistent on a model moved / rotated in the same
        // frame too
        vm->DefineNative("GetBoneLocalPosition", [](int argc, Value* args) -> Value {
            Scene* scene = ActiveScene();
            Entity e = argc >= 2 ? Target(args[0]) : Entity{};
            glm::mat4 m;
            if (!scene || !e || !RigConstraints::GetBoneModelTransform(*scene, (uint32_t)e, Text(args[1]), m))
                return Value::MakeNull();
            return Vec3(glm::vec3(m[3]));
        }, 2);
        // PlayerJoin(manager, device): a manual player join (-1 = keyboard) -> the new player id (-1
        // failed)
        vm->DefineNative("PlayerJoin", [](int argc, Value* args) -> Value {
            Scene* scene = ActiveScene();
            Entity m = argc >= 1 ? Target(args[0]) : Entity{};
            if (!scene || !m) return Value::MakeInt(-1);
            uint32_t id = PlayerInputs::JoinPlayer(*scene, (uint32_t)m, (int)Num(argc, args, 1, -1.0f));
            return Value::MakeInt(id ? (int64_t)id : -1);
        }, -1);

        // ================================================================ Colour (sprite / mesh / UI / text)
        // EntitySetColor(target, r, g, b, a = 1): Sprite Renderer, Mesh Renderer, UI Image, UI Text ya da Text Renderer
        vm->DefineNative("EntitySetColor", [](int argc, Value* args) -> Value {
            Entity e = argc >= 2 ? Target(args[0]) : Entity{};
            if (!e) return Value::MakeBool(false);
            const glm::vec4 c = ReadColor(argc, args, 1);
            if (auto* sr = Get<SpriteRendererComponent>(e)) { sr->Color = c; return Value::MakeBool(true); }
            if (auto* mr = Get<MeshRendererComponent>(e)) { MeshRendererMaterial::SetColor(*mr, c); return Value::MakeBool(true); }
            if (auto* img = Get<UIImageComponent>(e)) { img->Color = c; return Value::MakeBool(true); }
            if (auto* t = Get<UITextComponent>(e)) { t->Color = c; return Value::MakeBool(true); }
            if (auto* tr = Get<TextRendererComponent>(e)) { tr->Color = c; return Value::MakeBool(true); }
            return Value::MakeBool(false);
        }, -1);
        vm->DefineNative("EntityGetColor", [](int argc, Value* args) -> Value {
            Entity e = TargetArg(argc, args);
            glm::vec4 c(1.0f);
            if (auto* sr = Get<SpriteRendererComponent>(e)) c = sr->Color;
            else if (auto* mr = Get<MeshRendererComponent>(e)) c = MeshRendererMaterial::GetColor(*mr);
            else if (auto* img = Get<UIImageComponent>(e)) c = img->Color;
            else if (auto* t = Get<UITextComponent>(e)) c = t->Color;
            else if (auto* tr = Get<TextRendererComponent>(e)) c = tr->Color;
            else return Value::MakeNull();
            auto* m = new CQSMapObject();
            m->Entries["r"] = Value::MakeFloat(c.r);
            m->Entries["g"] = Value::MakeFloat(c.g);
            m->Entries["b"] = Value::MakeFloat(c.b);
            m->Entries["a"] = Value::MakeFloat(c.a);
            return Value::MakeObject(m);
        }, -1);

        // ================================================================ Particles
        vm->DefineNative("ParticlePlay", [](int argc, Value* args) -> Value {
            auto* ps = Particles(TargetArg(argc, args));
            if (!ps) return Value::MakeBool(false);
            ParticleSystem::Play(*ps);
            return Value::MakeBool(true);
        }, -1);
        vm->DefineNative("ParticlePause", [](int argc, Value* args) -> Value {
            auto* ps = Particles(TargetArg(argc, args));
            if (!ps) return Value::MakeBool(false);
            ParticleSystem::Pause(*ps);
            return Value::MakeBool(true);
        }, -1);
        // ParticleStop(target = this entity, clear = true): if clear is false the existing particles finish
        // their lifetime
        vm->DefineNative("ParticleStop", [](int argc, Value* args) -> Value {
            Entity e;
            bool clear = true;
            if (argc > 0 && args[0].IsBool()) { e = Current(); clear = args[0].AsBool(); }
            else { e = TargetArg(argc, args); if (argc > 1) clear = Truthy(args[1]); }
            auto* ps = Particles(e);
            if (!ps) return Value::MakeBool(false);
            ParticleSystem::Stop(*ps, clear);
            ps->RT->Started = true;   // so Play On Awake does not restart it
            return Value::MakeBool(true);
        }, -1);
        vm->DefineNative("ParticleRestart", [](int argc, Value* args) -> Value {
            auto* ps = Particles(TargetArg(argc, args));
            if (!ps) return Value::MakeBool(false);
            ParticleSystem::Restart(*ps);
            return Value::MakeBool(true);
        }, -1);
        vm->DefineNative("ParticleIsPlaying", [](int argc, Value* args) -> Value {
            auto* ps = Particles(TargetArg(argc, args));
            return Value::MakeBool(ps && ps->RT->Playing && !ps->RT->Paused);
        }, -1);
        vm->DefineNative("ParticleGetCount", [](int argc, Value* args) -> Value {
            auto* ps = Particles(TargetArg(argc, args));
            return Value::MakeInt(ps ? (int64_t)ps->RT->Particles.size() : 0);
        }, -1);
        // ParticleGetBounds(target = self) -> {min, max, center} in world space (null if there are no
        // particles)
        vm->DefineNative("ParticleGetBounds", [](int argc, Value* args) -> Value {
            Entity e = TargetArg(argc, args);
            auto* ps = Particles(e);
            if (!ps || ps->RT->Particles.empty()) return Value::MakeNull();
            const bool local = ps->SimulationSpace == ParticleSpace::Local;
            glm::mat4 world = WorldOf(e);
            glm::vec3 mn(1e30f), mx(-1e30f), sum(0.0f);
            for (const auto& p : ps->RT->Particles)
            {
                glm::vec3 wp = local ? glm::vec3(world * glm::vec4(p.Position, 1.0f)) : p.Position;
                mn = glm::min(mn, wp);
                mx = glm::max(mx, wp);
                sum += wp;
            }
            auto* m = new CQSMapObject();
            m->Entries["min"] = Vec3(mn);
            m->Entries["max"] = Vec3(mx);
            m->Entries["center"] = Vec3(sum / (float)ps->RT->Particles.size());
            return Value::MakeObject(m);
        }, -1);
        // ParticleEmit(count) from this entity; ParticleEmit(target, count)
        vm->DefineNative("ParticleEmit", [](int argc, Value* args) -> Value {
            if (argc < 1) return Value::MakeBool(false);
            Entity e = argc >= 2 ? Target(args[0]) : Current();
            auto* ps = Particles(e);
            if (!ps) return Value::MakeBool(false);
            const int count = std::clamp((int)Num(argc, args, argc >= 2 ? 1 : 0, 1.0f), 0, 100000);
            ParticleSystem::Emit(*ps, WorldOf(e), count);
            return Value::MakeBool(true);
        }, -1);
        // ParticleEmitAt(target, x, y, z, count = 10): emit from the given world point with the system's
        // settings
        vm->DefineNative("ParticleEmitAt", [](int argc, Value* args) -> Value {
            Entity e = argc >= 4 ? Target(args[0]) : Entity{};
            auto* ps = Particles(e);
            if (!ps) return Value::MakeBool(false);
            glm::mat4 world = WorldOf(e);
            world[3] = glm::vec4(Num(argc, args, 1), Num(argc, args, 2), Num(argc, args, 3), 1.0f);
            const int count = std::clamp((int)Num(argc, args, 4, 10.0f), 0, 100000);
            ParticleSystem::Emit(*ps, world, count);
            return Value::MakeBool(true);
        }, -1);
        vm->DefineNative("ParticleSetPreset", [](int argc, Value* args) -> Value {
            auto* ps = argc >= 2 ? Particles(Target(args[0])) : nullptr;
            return Value::MakeBool(ps && args[1].IsString() && ParticleSystem::ApplyPreset(*ps, args[1].AsString()->Value));
        }, 2);
        vm->DefineNative("ParticleSetColor", [](int argc, Value* args) -> Value {
            auto* ps = argc >= 2 ? Particles(Target(args[0])) : nullptr;
            if (!ps) return Value::MakeBool(false);
            ps->StartColorA = ps->StartColorB = ReadColor(argc, args, 1);
            return Value::MakeBool(true);
        }, -1);
        vm->DefineNative("ParticleSetRate", [](int argc, Value* args) -> Value {
            auto* ps = argc >= 2 ? Particles(Target(args[0])) : nullptr;
            if (!ps) return Value::MakeBool(false);
            ps->RateOverTime = std::max(0.0f, Num(argc, args, 1));
            return Value::MakeBool(true);
        }, 2);

        // VSTrace("Class", node): the visual script debugger (the generated code calls it; not shown in the node
        // library)
        vm->DefineNative("VSTrace", [](int argc, Value* args) -> Value {
            if (argc >= 2 && args[0].IsString())
                Visual::Debugger::Trace(args[0].AsString()->Value, (int)args[1].ToNumber());
            return Value::MakeNull();
        }, 2);

        // VSWatch("Class", node, "pin", value) -> value: a live pin value to the debugger (Unity Values / Unreal Watch)
        vm->DefineNative("VSWatch", [](int argc, Value* args) -> Value {
            if (argc < 4) return Value::MakeNull();
            if (Visual::Debugger::IsCapturingValues())
                Visual::Debugger::RecordValue(Text(args[0]), (int)args[1].ToNumber(), Text(args[2]), args[3].ToString());
            return args[3];
        }, 4);
        // VSGetVar("object" | "scene" | "application" | "saved", "name", default) / VSSetVar(scope, "name", value)
        vm->DefineNative("VSGetVar", [](int argc, Value* args) -> Value {
            if (argc < 2) return Value::MakeNull();
            const std::string scope = Text(args[0]), name = Text(args[1]);
            const Value def = argc > 2 ? args[2] : Value::MakeNull();
            if (scope == "saved")
                return LoadSavedVariable(name, def);
            CQSMapObject* store = VisualVariableStore(scope);
            if (!store) return def;
            auto it = store->Entries.find(name);
            if (it != store->Entries.end()) return it->second;
            store->Entries[name] = def;
            return def;
        }, 3);
        vm->DefineNative("VSSetVar", [](int argc, Value* args) -> Value {
            if (argc < 3) return Value::MakeNull();
            const std::string scope = Text(args[0]), name = Text(args[1]);
            if (scope == "saved")
                StoreSavedVariable(name, args[2]);
            else if (CQSMapObject* store = VisualVariableStore(scope))
                store->Entries[name] = args[2];
            return args[2];
        }, 3);
        // Event Dispatcher (Unreal): VSDispatchBind(target, "Dispatcher", "Method"), VSDispatchCall("Dispatcher", value) -> the
        // number run
        vm->DefineNative("VSDispatchBind", [](int argc, Value* args) -> Value {
            if (argc < 3) return Value::MakeBool(false);
            Entity owner = Target(args[0]), self = Current();
            if (!owner || !self) return Value::MakeBool(false);
            Visual::DispatcherRegistry::Bind((uint32_t)owner, Text(args[1]), (uint32_t)self, Text(args[2]));
            return Value::MakeBool(true);
        }, 3);
        vm->DefineNative("VSDispatchUnbind", [](int argc, Value* args) -> Value {
            if (argc < 3) return Value::MakeBool(false);
            Entity owner = Target(args[0]), self = Current();
            if (!owner || !self) return Value::MakeBool(false);
            Visual::DispatcherRegistry::Unbind((uint32_t)owner, Text(args[1]), (uint32_t)self, Text(args[2]));
            return Value::MakeBool(true);
        }, 3);
        vm->DefineNative("VSDispatchUnbindAll", [](int argc, Value* args) -> Value {
            if (argc < 2) return Value::MakeBool(false);
            Entity owner = Target(args[0]);
            if (!owner) return Value::MakeBool(false);
            Visual::DispatcherRegistry::UnbindAll((uint32_t)owner, Text(args[1]));
            return Value::MakeBool(true);
        }, 2);
        vm->DefineNative("VSDispatchCall", [](int argc, Value* args) -> Value {
            if (argc < 1) return Value::MakeInt(0);
            Entity owner = Current();
            if (!owner) return Value::MakeInt(0);
            std::vector<Value> payload;
            payload.push_back(argc > 1 ? args[1] : Value::MakeNull());
            int handled = 0;
            for (auto& b : Visual::DispatcherRegistry::Get((uint32_t)owner, Text(args[0])))
                if (Entity e = EntityFromId(b.Entity))
                    handled += SendTo(ScriptsOf(e), b.Method, payload);
            return Value::MakeInt(handled);
        }, 2);
        // VSImplements(target, "Interface"): does a script of the target implement the interface
        // (Blueprint Interface)
        vm->DefineNative("VSImplements", [](int argc, Value* args) -> Value {
            if (argc < 2) return Value::MakeBool(false);
            const std::string marker = "_cqi_" + Text(args[1]);
            for (auto& [runtime, instance] : ScriptsOf(Target(args[0])))
                if (!Scripting::ScriptRuntimes::IsRetired(instance) && runtime->HasMethod(instance, marker))
                    return Value::MakeBool(true);
            return Value::MakeBool(false);
        }, 2);
        // VSDictMerge(a, b) -> a new dictionary (the keys in b win)
        vm->DefineNative("VSDictMerge", [](int argc, Value* args) -> Value {
            auto* m = new CQSMapObject();
            for (int i = 0; i < argc && i < 2; ++i)
                if (args[i].IsMap())
                    for (auto& [k, v] : args[i].AsMap()->Entries) m->Entries[k] = v;
            return Value::MakeObject(m);
        }, 2);

        // ================================================================ Between scripts
        // SendMessage(target, "Method", args...) -> bool: calls the method on all scripts of the target entity (Unity SendMessage)
        vm->DefineNative("SendMessage", [](int argc, Value* args) -> Value {
            if (argc < 2) return Value::MakeBool(false);
            Entity e = Target(args[0]);
            const std::string method = Text(args[1]);
            return Value::MakeBool(SendTo(ScriptsOf(e), method, std::vector<Value>(args + 2, args + argc)) > 0);
        }, -1);
        // InvokeMethod(target, "Method", args...) -> value: calls the method on the first script that has it and gives its
        // return value (calls whose name is known only at run time, like a behaviour tree / state machine; null if there
        // is no method)
        vm->DefineNative("InvokeMethod", [](int argc, Value* args) -> Value {
            if (argc < 2) return Value::MakeNull();
            Entity e = Target(args[0]);
            const std::string method = Text(args[1]);
            for (auto& [runtime, instance] : ScriptsOf(e))
            {
                if (Scripting::ScriptRuntimes::IsRetired(instance) || !runtime->HasMethod(instance, method))
                    continue;
                Value result = Value::MakeNull();
                runtime->InvokeWithResult(instance, method, argc > 2 ? args + 2 : nullptr, argc - 2, &result);
                return result;
            }
            return Value::MakeNull();
        }, -1);
        // BroadcastMessage("Method", args...) -> int: to all active scripts in the scene (the number
        // of handlers)
        vm->DefineNative("BroadcastMessage", [](int argc, Value* args) -> Value {
            Scene* scene = ActiveScene();
            if (!scene || argc < 1) return Value::MakeInt(0);
            std::vector<std::pair<Scripting::ScriptRuntime*, void*>> targets;
            auto view = scene->m_Registry.view<ConquerorScriptComponent>();
            for (auto entity : view)
            {
                if (!scene->IsEntityActive(entity))
                    continue;
                for (auto& s : view.get<ConquerorScriptComponent>(entity).Scripts)
                    if (s.Instance && s.Runtime && !Scripting::ScriptRuntimes::IsRetired(s.Instance))
                        targets.emplace_back(static_cast<Scripting::ScriptRuntime*>(s.Runtime), s.Instance);
            }
            return Value::MakeInt(SendTo(targets, Text(args[0]), std::vector<Value>(args + 1, args + argc)));
        }, -1);
        // GetScriptField(target, "field") -> value (number / bool / text; null if missing)
        vm->DefineNative("GetScriptField", [](int argc, Value* args) -> Value {
            if (argc < 2) return Value::MakeNull();
            Entity e = Target(args[0]);
            const std::string field = Text(args[1]);
            for (auto& [runtime, instance] : ScriptsOf(e))
            {
                Scripting::ScriptValue v;
                if (runtime->GetField(instance, field, v))
                    return Scripting::ScriptRuntimes::ToValue(v);
            }
            // A script that has not started yet: the set value or the declared default
            if (e && e.HasComponent<ConquerorScriptComponent>())
                for (auto& script : e.GetComponent<ConquerorScriptComponent>().Scripts)
                {
                    if (script.Instance || script.bLoaded)
                        continue;
                    auto it = script.FieldOverrides.find(field);
                    if (it != script.FieldOverrides.end())
                        return Scripting::ScriptRuntimes::ToValue(it->second);
                    Scripting::ScriptValue def;
                    if (PendingScriptField(script, field, &def))
                        return Scripting::ScriptRuntimes::ToValue(def);
                }
            return Value::MakeNull();
        }, 2);
        // SetScriptField(target, "field", value) -> bool
        vm->DefineNative("SetScriptField", [](int argc, Value* args) -> Value {
            if (argc < 3) return Value::MakeBool(false);
            const std::string field = Text(args[1]);
            bool representable = false;
            const Scripting::ScriptValue v = Scripting::ScriptRuntimes::FromValue(args[2], &representable);
            if (!representable) return Value::MakeBool(false);
            Entity e = Target(args[0]);
            // First the script that really carries the field: with several scripts on an entity, a new (dynamic)
            // field must not be added to the first script (e.g. Health + FirstPersonShooter on the Player: "yaw"
            // was written into Health, the FPS never saw it)
            for (auto& [runtime, instance] : ScriptsOf(e))
            {
                Scripting::ScriptValue current;
                if (runtime->GetField(instance, field, current) && runtime->SetField(instance, field, v))
                    return Value::MakeBool(true);
            }
            // If none carries it, the old behaviour: the first script accepts the field (a dynamic
            // field)
            for (auto& [runtime, instance] : ScriptsOf(e))
                if (runtime->SetField(instance, field, v))
                    return Value::MakeBool(true);
            // A script that has not started yet (Instantiate / AddScript in the same frame): applied
            // before Awake
            if (e && e.HasComponent<ConquerorScriptComponent>())
                for (auto& script : e.GetComponent<ConquerorScriptComponent>().Scripts)
                    if (!script.Instance && !script.bLoaded && PendingScriptField(script, field, nullptr))
                    {
                        script.FieldOverrides[field] = v;
                        return Value::MakeBool(true);
                    }
            return Value::MakeBool(false);
        }, 3);
        vm->DefineNative("HasScript", [](int argc, Value* args) -> Value {
            Entity e = TargetArg(argc, args);
            if (!e || !e.HasComponent<ConquerorScriptComponent>()) return Value::MakeBool(false);
            if (argc < 2) return Value::MakeBool(!e.GetComponent<ConquerorScriptComponent>().Scripts.empty());
            const std::string name = Text(args[1]);
            for (auto& s : e.GetComponent<ConquerorScriptComponent>().Scripts)
            {
                const std::filesystem::path p(s.ScriptPath);
                if (s.ScriptPath == name || p.filename().string() == name || p.stem().string() == name || s.ClassName == name)
                    return Value::MakeBool(true);
            }
            return Value::MakeBool(false);
        }, -1);
        // FindEntitiesWithScript("Enemy") -> [entity]: the active entities with a script whose class name / file
        // name matches
        vm->DefineNative("FindEntitiesWithScript", [](int argc, Value* args) -> Value {
            auto* list = new CQSListObject();
            Scene* scene = ActiveScene();
            if (!scene || argc < 1) return Value::MakeObject(list);
            const std::string name = Text(args[0]);
            auto view = scene->m_Registry.view<ConquerorScriptComponent>();
            for (auto h : view)
            {
                if (!scene->IsEntityActive(h))
                    continue;
                for (auto& s : view.get<ConquerorScriptComponent>(h).Scripts)
                {
                    const std::filesystem::path p(s.ScriptPath);
                    if (s.ClassName == name || p.stem().string() == name || p.filename().string() == name)
                    {
                        list->Elements.push_back(Value::MakeInt((int64_t)(uint32_t)h));
                        break;
                    }
                }
            }
            return Value::MakeObject(list);
        }, 1);
        // FindEntitiesWithComponent("Camera") -> [entity]: the active entities with the component
        vm->DefineNative("FindEntitiesWithComponent", [](int argc, Value* args) -> Value {
            auto* list = new CQSListObject();
            Scene* scene = ActiveScene();
            ComponentInfo* info = argc >= 1 ? ComponentRegistry::Find(Text(args[0])) : nullptr;
            if (!scene || !info) return Value::MakeObject(list);
            auto view = scene->m_Registry.view<TagComponent>();
            for (auto h : view)
            {
                Entity e{ h, scene };
                if (scene->IsEntityActive(h) && info->Has(e))
                    list->Elements.push_back(Value::MakeInt((int64_t)(uint32_t)h));
            }
            return Value::MakeObject(list);
        }, 1);
        // AddScript(target, "Assets/Scripts/Enemy.cqs") -> bool: Awake/Start run at the start of the next
        // frame
        vm->DefineNative("AddScript", [](int argc, Value* args) -> Value {
            Entity e = argc >= 2 ? Target(args[0]) : Entity{};
            if (!e) return Value::MakeBool(false);
            const std::string path = Text(args[1]);
            if (path.empty() || !Scripting::ScriptRuntimes::ForPath(path)) return Value::MakeBool(false);
            if (!e.HasComponent<ConquerorScriptComponent>()) e.AddComponent<ConquerorScriptComponent>();
            ConquerorScriptData data;
            data.ScriptPath = path;
            e.GetComponent<ConquerorScriptComponent>().Scripts.push_back(std::move(data));
            return Value::MakeBool(true);
        }, 2);
        // Values shared between scripts (and scene changes) for the whole game: number / bool / text
        vm->DefineNative("GlobalSet", [](int argc, Value* args) -> Value {
            if (argc < 2) return Value::MakeBool(false);
            bool representable = false;
            Scripting::ScriptValue v = Scripting::ScriptRuntimes::FromValue(args[1], &representable);
            if (!representable) return Value::MakeBool(false);
            if (v.Type == Scripting::ScriptValue::Kind::Null) Scripting::ScriptRuntimes::Globals().erase(Text(args[0]));
            else Scripting::ScriptRuntimes::Globals()[Text(args[0])] = std::move(v);
            return Value::MakeBool(true);
        }, 2);
        vm->DefineNative("GlobalGet", [](int argc, Value* args) -> Value {
            if (argc < 1) return Value::MakeNull();
            auto& g = Scripting::ScriptRuntimes::Globals();
            auto it = g.find(Text(args[0]));
            if (it == g.end()) return argc > 1 ? args[1] : Value::MakeNull();
            return Scripting::ScriptRuntimes::ToValue(it->second);
        }, -1);
        vm->DefineNative("GlobalHas", [](int argc, Value* args) -> Value {
            return Value::MakeBool(argc > 0 && Scripting::ScriptRuntimes::Globals().count(Text(args[0])) != 0);
        }, 1);

        // ================================================================ Button glyphs / Steam Deck
        // GetGamepadStyle() -> "Keyboard" | "Xbox" | "PlayStation" | "Nintendo" | "SteamDeck" (the glyphs shown now)
        vm->DefineNative("GetGamepadStyle", [](int, Value*) -> Value {
            return Value::MakeString(InputGlyphs::StyleName(InputGlyphs::ActiveStyle()));
        }, 0);
        // IsUsingGamepad() -> is the last used device a gamepad
        vm->DefineNative("IsUsingGamepad", [](int, Value*) -> Value { return Value::MakeBool(InputGlyphs::UsingGamepad()); }, 0);
        // GetButtonGlyph("a|key_space" | "Jump") -> the path of the glyph texture (for a UI Image /
        // Raw Image)
        vm->DefineNative("GetButtonGlyph", [](int argc, Value* args) -> Value {
            return Value::MakeString(argc >= 1 ? InputGlyphs::Resolve(Text(args[0])) : std::string());
        }, 1);
        // GetButtonLabel("a") -> "A" / "Cross" / "Space" ...
        vm->DefineNative("GetButtonLabel", [](int argc, Value* args) -> Value {
            return Value::MakeString(argc >= 1 ? InputGlyphs::Label(Text(args[0])) : std::string());
        }, 1);
        // SetGlyphStyle("auto" | "keyboard" | "xbox" | "playstation" | "nintendo" | "deck")
        vm->DefineNative("SetGlyphStyle", [](int argc, Value* args) -> Value {
            InputGlyphs::SetForcedStyle(argc >= 1 ? Text(args[0]) : std::string("auto"));
            return Value::MakeNull();
        }, 1);
        vm->DefineNative("IsSteamDeck", [](int, Value*) -> Value { return Value::MakeBool(Platform::IsSteamDeck()); }, 0);

        // ================================================================ Audio: fire-and-forget and other entities' sources
        // AudioPlayOneShot("Assets/Audio/jump.wav", volume = 1, pitch = 1, pan = 0, group = "SFX") -> handle
        vm->DefineNative("AudioPlayOneShot", [](int argc, Value* args) -> Value {
            if (argc < 1) return Value::MakeInt(0);
            const std::string path = SceneSerializer::ResolveAssetPath(Text(args[0]));
            return Value::MakeInt(AudioOneShots::Play(path, Num(argc, args, 1, 1.0f), Num(argc, args, 2, 1.0f), Num(argc, args, 3, 0.0f),
                                                      argc > 4 ? Text(args[4]) : std::string("SFX")));
        }, -1);
        // AudioPlayOneShotAt(path, x, y, z, volume = 1, pitch = 1, group = "SFX") -> handle (3D
        // positioned)
        vm->DefineNative("AudioPlayOneShotAt", [](int argc, Value* args) -> Value {
            if (argc < 4) return Value::MakeInt(0);
            const std::string path = SceneSerializer::ResolveAssetPath(Text(args[0]));
            return Value::MakeInt(AudioOneShots::PlayAt(path, { Num(argc, args, 1), Num(argc, args, 2), Num(argc, args, 3) },
                                                        Num(argc, args, 4, 1.0f), Num(argc, args, 5, 1.0f), argc > 6 ? Text(args[6]) : std::string("SFX")));
        }, -1);
        vm->DefineNative("AudioStopOneShot", [](int argc, Value* args) -> Value {
            if (argc > 0) AudioOneShots::Stop((uint32_t)args[0].ToInt());
            return Value::MakeNull();
        }, 1);
        vm->DefineNative("AudioIsOneShotPlaying", [](int argc, Value* args) -> Value {
            return Value::MakeBool(argc > 0 && AudioOneShots::IsPlaying((uint32_t)args[0].ToInt()));
        }, 1);
        vm->DefineNative("AudioStopAllOneShots", [](int, Value*) -> Value {
            AudioOneShots::StopAll();
            return Value::MakeNull();
        }, 0);
        // Another entity's Audio Source (music / ambient sound objects)
        vm->DefineNative("AudioPlayEntity", [](int argc, Value* args) -> Value {
            auto* asc = Get<AudioSourceComponent>(TargetArg(argc, args));
            if (!asc) return Value::MakeBool(false);
            if (InteractiveMusic::IsAsset(asc->FilePath))
                return Value::MakeBool(ActiveScene() && InteractiveMusic::Play(*ActiveScene(), (uint32_t)TargetArg(argc, args)));
            if (AudioRandomContainers::IsAsset(asc->FilePath))
                asc->ContainerRequest = true;   // Audio Random Container: a new clip on every Play
            else if (auto* src = static_cast<AudioSource*>(asc->RuntimeSound))
                src->Play();
            else
                asc->PlayOnAwake = true;   // not loaded yet: plays once loaded
            asc->IsPlaying = true;
            return Value::MakeBool(true);
        }, -1);
        vm->DefineNative("AudioStopEntity", [](int argc, Value* args) -> Value {
            auto* asc = Get<AudioSourceComponent>(TargetArg(argc, args));
            if (!asc) return Value::MakeBool(false);
            if (InteractiveMusic::IsAsset(asc->FilePath) && ActiveScene())
                InteractiveMusic::Stop(*ActiveScene(), (uint32_t)TargetArg(argc, args));
            if (auto* src = static_cast<AudioSource*>(asc->RuntimeSound))
                src->Stop();
            asc->IsPlaying = false;
            return Value::MakeBool(true);
        }, -1);
        // ---------------------------------------------------------------- Godot controls (UIControls): actions and lists
        auto listArg = [](const Value& v) {
            std::vector<std::string> out;
            if (v.IsList())
                for (const auto& x : v.AsList()->Elements) out.push_back(x.ToString());
            return out;
        };
        // PopupMenuShow([target,] x, y): open the popup menu with its top-left corner at this point in the object's
        // local space (bottom-left origin)
        vm->DefineNative("PopupMenuShow", [](int argc, Value* args) -> Value {
            auto* pm = Get<UIPopupMenuComponent>(argc >= 3 ? Target(args[0]) : Current());
            if (!pm) return Value::MakeBool(false);
            const int o = argc >= 3 ? 1 : 0;
            if (argc >= 2) pm->Position = { Num(argc, args, o), Num(argc, args, o + 1) };
            pm->Visible = true;
            return Value::MakeBool(true);
        }, -1);
        vm->DefineNative("PopupMenuHide", [](int argc, Value* args) -> Value {
            auto* pm = Get<UIPopupMenuComponent>(TargetArg(argc, args));
            if (pm) pm->Visible = false;
            return Value::MakeBool(pm != nullptr);
        }, -1);
        // MenuSetItems(target, ["New", "-", "[x] Grid", "!Disabled"]): the Menu Button / Popup Menu
        // items
        vm->DefineNative("MenuSetItems", [listArg](int argc, Value* args) -> Value {
            Entity e = argc >= 2 ? Target(args[0]) : Entity{};
            if (!e || argc < 2) return Value::MakeBool(false);
            if (auto* mb = Get<UIMenuButtonComponent>(e)) { mb->Items = listArg(args[1]); return Value::MakeBool(true); }
            if (auto* pm = Get<UIPopupMenuComponent>(e)) { pm->Items = listArg(args[1]); return Value::MakeBool(true); }
            return Value::MakeBool(false);
        }, 2);
        // MenuBarAddMenu(target, "View", ["Zoom In", "Zoom Out"]) -> index
        vm->DefineNative("MenuBarAddMenu", [listArg](int argc, Value* args) -> Value {
            auto* bar = argc >= 2 ? Get<UIMenuBarComponent>(Target(args[0])) : nullptr;
            if (!bar) return Value::MakeInt(-1);
            bar->Menus.push_back({ args[1].ToString(), argc >= 3 ? listArg(args[2]) : std::vector<std::string>{} });
            return Value::MakeInt((int64_t)bar->Menus.size() - 1);
        }, -1);
        vm->DefineNative("TabBarAddTab", [](int argc, Value* args) -> Value {
            auto* tb = argc >= 2 ? Get<UITabBarComponent>(Target(args[0])) : nullptr;
            if (!tb) return Value::MakeInt(-1);
            tb->Tabs.push_back(args[1].ToString());
            return Value::MakeInt((int64_t)tb->Tabs.size() - 1);
        }, 2);
        // Item List
        vm->DefineNative("ItemListAddItem", [](int argc, Value* args) -> Value {
            auto* l = argc >= 2 ? Get<UIItemListComponent>(Target(args[0])) : nullptr;
            if (!l) return Value::MakeInt(-1);
            l->Items.push_back({ args[1].ToString(), argc >= 3 ? args[2].ToString() : std::string(), false });
            return Value::MakeInt((int64_t)l->Items.size() - 1);
        }, -1);
        vm->DefineNative("ItemListClear", [](int argc, Value* args) -> Value {
            auto* l = Get<UIItemListComponent>(TargetArg(argc, args));
            if (l) { l->Items.clear(); l->Selected.clear(); l->ScrollOffset = 0.0f; }
            return Value::MakeBool(l != nullptr);
        }, -1);
        vm->DefineNative("ItemListGetSelected", [](int argc, Value* args) -> Value {
            auto* l = Get<UIItemListComponent>(TargetArg(argc, args));
            auto* list = new CQSListObject();
            if (l) for (int i : l->Selected) list->Elements.push_back(Value::MakeInt(i));
            return Value::MakeObject(list);
        }, -1);
        vm->DefineNative("ItemListSelect", [](int argc, Value* args) -> Value {
            auto* l = argc >= 2 ? Get<UIItemListComponent>(Target(args[0])) : nullptr;
            const int i = (int)Num(argc, args, 1);
            if (!l || i < 0 || i >= (int)l->Items.size()) return Value::MakeBool(false);
            l->Selected.assign(1, i);
            return Value::MakeBool(true);
        }, 2);
        vm->DefineNative("ItemListGetItemText", [](int argc, Value* args) -> Value {
            auto* l = argc >= 2 ? Get<UIItemListComponent>(Target(args[0])) : nullptr;
            const int i = (int)Num(argc, args, 1);
            return Value::MakeString(l && i >= 0 && i < (int)l->Items.size() ? l->Items[(size_t)i].Text : std::string());
        }, 2);
        // Tree
        vm->DefineNative("TreeAddItem", [](int argc, Value* args) -> Value {
            auto* t = argc >= 2 ? Get<UITreeComponent>(Target(args[0])) : nullptr;
            if (!t) return Value::MakeInt(-1);
            t->Items.push_back({ args[1].ToString(), argc >= 3 ? (int)Num(argc, args, 2) : 0, false });
            return Value::MakeInt((int64_t)t->Items.size() - 1);
        }, -1);
        vm->DefineNative("TreeClear", [](int argc, Value* args) -> Value {
            auto* t = Get<UITreeComponent>(TargetArg(argc, args));
            if (t) { t->Items.clear(); t->Selected = -1; t->ScrollOffset = 0.0f; }
            return Value::MakeBool(t != nullptr);
        }, -1);
        vm->DefineNative("TreeGetSelected", [](int argc, Value* args) -> Value {
            auto* t = Get<UITreeComponent>(TargetArg(argc, args));
            return Value::MakeInt(t ? t->Selected : -1);
        }, -1);
        vm->DefineNative("TreeGetItemText", [](int argc, Value* args) -> Value {
            auto* t = argc >= 2 ? Get<UITreeComponent>(Target(args[0])) : nullptr;
            const int i = (int)Num(argc, args, 1);
            return Value::MakeString(t && i >= 0 && i < (int)t->Items.size() ? t->Items[(size_t)i].Text : std::string());
        }, 2);
        vm->DefineNative("TreeSetCollapsed", [](int argc, Value* args) -> Value {
            auto* t = argc >= 3 ? Get<UITreeComponent>(Target(args[0])) : nullptr;
            const int i = (int)Num(argc, args, 1);
            if (!t || i < 0 || i >= (int)t->Items.size()) return Value::MakeBool(false);
            t->Items[(size_t)i].Collapsed = args[2].IsTruthy();
            return Value::MakeBool(true);
        }, 3);
        // Dialogs
        vm->DefineNative("DialogPopup", [](int argc, Value* args) -> Value {
            Entity e = argc >= 1 ? Target(args[0]) : Current();
            if (auto* d = Get<UIDialogComponent>(e)) { if (argc >= 2) d->Text = args[1].ToString(); d->Visible = true; return Value::MakeBool(true); }
            if (auto* f = Get<UIFileDialogComponent>(e)) { f->Visible = true; f->NeedsRefresh = true; return Value::MakeBool(true); }
            return Value::MakeBool(false);
        }, -1);
        vm->DefineNative("DialogHide", [](int argc, Value* args) -> Value {
            Entity e = TargetArg(argc, args);
            if (auto* d = Get<UIDialogComponent>(e)) { d->Visible = false; return Value::MakeBool(true); }
            if (auto* f = Get<UIFileDialogComponent>(e)) { f->Visible = false; return Value::MakeBool(true); }
            return Value::MakeBool(false);
        }, -1);
        vm->DefineNative("FileDialogPopup", [](int argc, Value* args) -> Value {
            auto* f = Get<UIFileDialogComponent>(TargetArg(argc, args));
            if (!f) return Value::MakeBool(false);
            f->Visible = true;
            f->NeedsRefresh = true;
            return Value::MakeBool(true);
        }, -1);
        // FileDialogGetPath([target]) -> the last chosen path (Open Files: the first; all with
        // FileDialogGetPaths)
        vm->DefineNative("FileDialogGetPath", [](int argc, Value* args) -> Value {
            auto* f = Get<UIFileDialogComponent>(TargetArg(argc, args));
            if (!f) return Value::MakeString("");
            return Value::MakeString(f->LastSelected.substr(0, f->LastSelected.find(';')));
        }, -1);
        vm->DefineNative("FileDialogGetPaths", [](int argc, Value* args) -> Value {
            auto* f = Get<UIFileDialogComponent>(TargetArg(argc, args));
            auto* list = new CQSListObject();
            if (f)
            {
                size_t start = 0;
                while (start < f->LastSelected.size())
                {
                    size_t end = f->LastSelected.find(';', start);
                    if (end == std::string::npos) end = f->LastSelected.size();
                    list->Elements.push_back(Value::MakeString(f->LastSelected.substr(start, end - start)));
                    start = end + 1;
                }
            }
            return Value::MakeObject(list);
        }, -1);
        // Graph Edit
        vm->DefineNative("GraphEditConnect", [](int argc, Value* args) -> Value {
            Scene* scene = ActiveScene();
            auto* g = argc >= 5 ? Get<UIGraphEditComponent>(Target(args[0])) : nullptr;
            Entity from = argc >= 5 ? Target(args[1]) : Entity{}, to = argc >= 5 ? Target(args[3]) : Entity{};
            if (!scene || !g || !from || !to) return Value::MakeBool(false);
            const UIGraphEditComponent::Connection c{ (uint64_t)from.GetComponent<IDComponent>().ID, (int)Num(argc, args, 2), (uint64_t)to.GetComponent<IDComponent>().ID, (int)Num(argc, args, 4) };
            for (const auto& x : g->Connections)
                if (x.From == c.From && x.FromPort == c.FromPort && x.To == c.To && x.ToPort == c.ToPort) return Value::MakeBool(true);
            g->Connections.push_back(c);
            return Value::MakeBool(true);
        }, 5);
        vm->DefineNative("GraphEditDisconnect", [](int argc, Value* args) -> Value {
            auto* g = argc >= 5 ? Get<UIGraphEditComponent>(Target(args[0])) : nullptr;
            Entity from = argc >= 5 ? Target(args[1]) : Entity{}, to = argc >= 5 ? Target(args[3]) : Entity{};
            if (!g || !from || !to) return Value::MakeBool(false);
            const uint64_t f = from.GetComponent<IDComponent>().ID, t = to.GetComponent<IDComponent>().ID;
            const size_t before = g->Connections.size();
            g->Connections.erase(std::remove_if(g->Connections.begin(), g->Connections.end(), [&](const auto& x) {
                return x.From == f && x.FromPort == (int)Num(argc, args, 2) && x.To == t && x.ToPort == (int)Num(argc, args, 4);
            }), g->Connections.end());
            return Value::MakeBool(g->Connections.size() != before);
        }, 5);
        // GraphEditGetConnections(target) -> [{from, fromPort, to, toPort}] (node names)
        vm->DefineNative("GraphEditGetConnections", [](int argc, Value* args) -> Value {
            Scene* scene = ActiveScene();
            auto* g = Get<UIGraphEditComponent>(TargetArg(argc, args));
            auto* list = new CQSListObject();
            if (scene && g)
                for (const auto& c : g->Connections)
                {
                    Entity from = scene->FindEntityByUUID(c.From), to = scene->FindEntityByUUID(c.To);
                    auto* m = new CQSMapObject();
                    m->Entries["from"] = Value::MakeString(from ? from.GetComponent<TagComponent>().Tag : std::string());
                    m->Entries["fromPort"] = Value::MakeInt(c.FromPort);
                    m->Entries["to"] = Value::MakeString(to ? to.GetComponent<TagComponent>().Tag : std::string());
                    m->Entries["toPort"] = Value::MakeInt(c.ToPort);
                    list->Elements.push_back(Value::MakeObject(m));
                }
            return Value::MakeObject(list);
        }, -1);

        // ---------------------------------------------------------------- Interactive music (Godot AudioStreamInteractive / Synchronized)
        // MusicSwitchToClip([target,] "Battle" | 2) -> bool: switch to the clip by the transition table (on the next beat / bar / at the end ...)
        vm->DefineNative("MusicSwitchToClip", [](int argc, Value* args) -> Value {
            Scene* scene = ActiveScene();
            Entity e = argc >= 2 ? Target(args[0]) : Current();
            if (!scene || !e || argc < 1) return Value::MakeBool(false);
            const Value& clip = args[argc >= 2 ? 1 : 0];
            const std::string name = clip.IsString() ? clip.AsString()->Value : std::to_string((int64_t)clip.ToNumber());
            return Value::MakeBool(InteractiveMusic::SwitchToClip(*scene, (uint32_t)e, name));
        }, -1);
        vm->DefineNative("MusicGetCurrentClip", [](int argc, Value* args) -> Value {
            Scene* scene = ActiveScene();
            Entity e = TargetArg(argc, args);
            return Value::MakeString(scene && e ? InteractiveMusic::GetCurrentClip(*scene, (uint32_t)e) : std::string());
        }, -1);
        // MusicSetLayerVolume([target,] layer, volumeDb) -> bool: the volume of a Synchronized layer (vertical
        // layering)
        vm->DefineNative("MusicSetLayerVolume", [](int argc, Value* args) -> Value {
            Scene* scene = ActiveScene();
            const int o = argc >= 3 ? 1 : 0;
            Entity e = argc >= 3 ? Target(args[0]) : Current();
            if (!scene || !e || argc < 2) return Value::MakeBool(false);
            return Value::MakeBool(InteractiveMusic::SetLayerVolume(*scene, (uint32_t)e, (int)Num(argc, args, o), Num(argc, args, o + 1)));
        }, -1);
        vm->DefineNative("MusicGetPosition", [](int argc, Value* args) -> Value {
            Scene* scene = ActiveScene();
            Entity e = TargetArg(argc, args);
            return Value::MakeFloat(scene && e ? InteractiveMusic::GetPosition(*scene, (uint32_t)e) : 0.0f);
        }, -1);

        // ---------------------------------------------------------------- OpenXR headset (Unity XR InputDevices / Unreal Head Mounted Display)
        // Hand: 0 / "left" left, 1 / "right" right. Positions in tracking space (Stage: floor origin, metres)
        static auto xrHand = [](int argc, Value* args, int i) -> int {
            if (i >= argc) return 1;
            if (args[i].IsString()) { const std::string s = args[i].AsString()->Value; return s == "left" || s == "Left" || s == "L" ? 0 : 1; }
            return (int)args[i].ToNumber() == 0 ? 0 : 1;
        };
        vm->DefineNative("XRIsHeadsetActive", [](int, Value*) -> Value { return Value::MakeBool(OpenXR::IsRunning()); }, 0);
        vm->DefineNative("XRGetHeadsetName", [](int, Value*) -> Value { return Value::MakeString(OpenXR::GetStatus().System); }, 0);
        vm->DefineNative("XRGetRuntimeName", [](int, Value*) -> Value { return Value::MakeString(OpenXR::GetStatus().Runtime); }, 0);
        vm->DefineNative("XRGetHeadPosition", [](int, Value*) -> Value {
            glm::vec3 p(0.0f); glm::quat q(1.0f, 0.0f, 0.0f, 0.0f);
            return OpenXR::HeadPose(p, q) ? Vec3(p) : Value::MakeNull();
        }, 0);
        vm->DefineNative("XRGetHandPosition", [](int argc, Value* args) -> Value {
            glm::vec3 p(0.0f); glm::quat q(1.0f, 0.0f, 0.0f, 0.0f);
            return OpenXR::HandPose(xrHand(argc, args, 0), p, q) ? Vec3(p) : Value::MakeNull();
        }, 1);
        // Rotations are Euler degrees (the same layout as EntitySetRotation): given as a local rotation the
        // pose is exact
        vm->DefineNative("XRGetHeadRotation", [](int, Value*) -> Value {
            glm::vec3 p(0.0f); glm::quat q(1.0f, 0.0f, 0.0f, 0.0f);
            return OpenXR::HeadPose(p, q) ? Vec3(glm::degrees(glm::eulerAngles(q))) : Value::MakeNull();
        }, 0);
        vm->DefineNative("XRGetHandRotation", [](int argc, Value* args) -> Value {
            glm::vec3 p(0.0f); glm::quat q(1.0f, 0.0f, 0.0f, 0.0f);
            return OpenXR::HandPose(xrHand(argc, args, 0), p, q) ? Vec3(glm::degrees(glm::eulerAngles(q))) : Value::MakeNull();
        }, 1);
        // XRGetButton(hand, "trigger" | "grip" | "primary" | "secondary" | "menu" | "thumbstick") -> 0..1
        vm->DefineNative("XRGetButton", [](int argc, Value* args) -> Value {
            const OpenXR::HandInput in = OpenXR::Hand(xrHand(argc, args, 0));
            const std::string b = argc >= 2 ? Text(args[1]) : std::string("trigger");
            const float v = b == "grip" ? in.Grip : b == "primary" ? (in.Primary ? 1.0f : 0.0f) : b == "secondary" ? (in.Secondary ? 1.0f : 0.0f)
                          : b == "menu" ? (in.Menu ? 1.0f : 0.0f) : b == "thumbstick" ? (in.StickClick ? 1.0f : 0.0f) : in.Trigger;
            return Value::MakeFloat(v);
        }, 2);
        vm->DefineNative("XRGetThumbstick", [](int argc, Value* args) -> Value { return Vec2(OpenXR::Hand(xrHand(argc, args, 0)).Stick); }, 1);
        // ---------------------------------------------------------------- ARCore (Unity AR Foundation ARSession / ARPlaneManager / ARRaycastManager)
        // ARIsAvailable: is a real AR session running (otherwise the template uses AR Simulation)
        vm->DefineNative("ARIsAvailable", [](int, Value*) -> Value { return Value::MakeBool(ARCore::IsRunning()); }, 0);
        vm->DefineNative("ARGetTrackingState", [](int, Value*) -> Value { return Value::MakeString(ARCore::GetTrackingState()); }, 0);
        vm->DefineNative("ARGetCameraPosition", [](int, Value*) -> Value {
            glm::vec3 p(0.0f); glm::quat q(1.0f, 0.0f, 0.0f, 0.0f);
            return ARCore::CameraPose(p, q) ? Vec3(p) : Value::MakeNull();
        }, 0);
        vm->DefineNative("ARGetCameraRotation", [](int, Value*) -> Value {
            glm::vec3 p(0.0f); glm::quat q(1.0f, 0.0f, 0.0f, 0.0f);
            return ARCore::CameraPose(p, q) ? Vec3(glm::degrees(glm::eulerAngles(q))) : Value::MakeNull();
        }, 0);
        vm->DefineNative("ARGetCameraFov", [](int, Value*) -> Value { return Value::MakeFloat(ARCore::CameraFovY()); }, 0);
        // Why the tracking is "Limited": "", "InsufficientLight", "ExcessiveMotion", "InsufficientFeatures", "CameraUnavailable", "Relocalizing", "BadState"
        vm->DefineNative("ARGetTrackingFailure", [](int, Value*) -> Value { return Value::MakeString(ARCore::GetTrackingFailure()); }, 0);
        vm->DefineNative("ARGetPlanesVersion", [](int, Value*) -> Value { return Value::MakeInt((int64_t)ARCore::PlanesVersion()); }, 0);
        // ARGetFloor(withOutline = true) -> {height, area, estimated, version, outline: [[{x, z}]]} | null
        vm->DefineNative("ARGetFloor", [](int argCount, Value* args) -> Value {
            const ARCore::Floor& floor = ARCore::GetFloor();
            if (!ARCore::IsRunning() || !floor.Known)
                return Value::MakeNull();
            auto* m = new CQSMapObject();
            m->Entries["height"] = Value::MakeFloat(floor.Height);
            m->Entries["area"] = Value::MakeFloat(floor.Area);
            m->Entries["estimated"] = Value::MakeBool(floor.Estimated);
            m->Entries["version"] = Value::MakeInt((int64_t)floor.Version);
            if (argCount > 0 && !args[0].IsTruthy())
                return Value::MakeObject(m);
            auto* outline = new CQSListObject();
            for (const auto& loop : floor.Outline)
            {
                auto* points = new CQSListObject();
                for (const glm::vec2& v : loop)
                {
                    auto* p = new CQSMapObject();
                    p->Entries["x"] = Value::MakeFloat(v.x);
                    p->Entries["z"] = Value::MakeFloat(v.y);
                    points->Elements.push_back(Value::MakeObject(p));
                }
                outline->Elements.push_back(Value::MakeObject(points));
            }
            m->Entries["outline"] = Value::MakeObject(outline);
            return Value::MakeObject(m);
        }, -1);
        // ARGetLightEstimate() -> {intensity, r, g, b} | null: the light of the room in the camera picture (1 = a normally lit room, linear)
        vm->DefineNative("ARGetLightEstimate", [](int, Value*) -> Value {
            const ARCore::LightEstimate& light = ARCore::GetLightEstimate();
            if (!ARCore::IsRunning() || !light.Valid)
                return Value::MakeNull();
            auto* m = new CQSMapObject();
            m->Entries["intensity"] = Value::MakeFloat(light.Intensity);
            m->Entries["r"] = Value::MakeFloat(light.Color.r);
            m->Entries["g"] = Value::MakeFloat(light.Color.g);
            m->Entries["b"] = Value::MakeFloat(light.Color.b);
            return Value::MakeObject(m);
        }, 0);
        // ARCreateAnchor(x, y, z, yaw = 0) -> string | null, ARGetAnchor(id) -> {position, rotation, tracking} | null, ARRemoveAnchor(id)
        vm->DefineNative("ARCreateAnchor", [](int argc, Value* args) -> Value {
            const uint64_t id = ARCore::CreateAnchor({ Num(argc, args, 0), Num(argc, args, 1), Num(argc, args, 2) },
                                                     glm::angleAxis(glm::radians(Num(argc, args, 3)), glm::vec3(0.0f, 1.0f, 0.0f)));
            return id ? Value::MakeString(std::to_string(id)) : Value::MakeNull();
        }, -1);
        const auto anchorId = [](int argc, Value* args) -> uint64_t { return argc >= 1 && !args[0].IsNull() ? std::strtoull(Text(args[0]).c_str(), nullptr, 10) : 0; };
        vm->DefineNative("ARGetAnchor", [anchorId](int argc, Value* args) -> Value {
            glm::vec3 p(0.0f);
            glm::quat q(1.0f, 0.0f, 0.0f, 0.0f);
            const ARCore::AnchorState state = ARCore::AnchorPose(anchorId(argc, args), p, q);
            if (state == ARCore::AnchorState::None)
                return Value::MakeNull();
            const glm::vec3 forward = q * glm::vec3(0.0f, 0.0f, 1.0f);
            auto* m = new CQSMapObject();
            m->Entries["position"] = Vec3(p);
            m->Entries["rotation"] = Vec3(glm::degrees(glm::eulerAngles(q)));
            m->Entries["yaw"] = Value::MakeFloat(glm::degrees(std::atan2(forward.x, forward.z)));
            m->Entries["tracking"] = Value::MakeBool(state == ARCore::AnchorState::Tracking);
            return Value::MakeObject(m);
        }, 1);
        vm->DefineNative("ARRemoveAnchor", [anchorId](int argc, Value* args) -> Value {
            ARCore::RemoveAnchor(anchorId(argc, args));
            return Value::MakeNull();
        }, 1);
        // ARGetPlanes() -> [{id, position, rotation, extentX, extentZ, type: "Horizontal" | "Ceiling" | "Vertical", label: "Floor" | "Raised" | "Wall"
        // | "Ceiling" | "Other", polygon: [{x, y}], boundary: [{x, y, z}]}]
        vm->DefineNative("ARGetPlanes", [](int, Value*) -> Value {
            auto* list = new CQSListObject();
            for (const auto& p : ARCore::GetPlanes())
            {
                auto* m = new CQSMapObject();
                m->Entries["id"] = Value::MakeString(std::to_string(p.Id));
                m->Entries["position"] = Vec3(p.Position);
                m->Entries["rotation"] = Vec3(glm::degrees(glm::eulerAngles(p.Rotation)));
                m->Entries["extentX"] = Value::MakeFloat(p.ExtentX);
                m->Entries["extentZ"] = Value::MakeFloat(p.ExtentZ);
                m->Entries["type"] = Value::MakeString(p.Type == 2 ? "Vertical" : p.Type == 1 ? "Ceiling" : "Horizontal");
                static const char* const kLabels[] = { "Other", "Floor", "Raised", "Wall", "Ceiling" };
                m->Entries["label"] = Value::MakeString(kLabels[std::clamp((int)p.Label, 0, 4)]);
                m->Entries["estimated"] = Value::MakeBool(p.Estimated);   // found in the feature points by the engine, not reported by the device
                auto* poly = new CQSListObject();
                for (const auto& v : p.Polygon)
                    poly->Elements.push_back(Vec2(v));
                m->Entries["polygon"] = Value::MakeObject(poly);
                // The boundary in world space (the centre pose applied): scripts draw it / check whether inside without
                // computing rotations
                auto* boundary = new CQSListObject();
                for (const auto& v : p.Polygon)
                    boundary->Elements.push_back(Vec3(p.Position + p.Rotation * glm::vec3(v.x, 0.0f, v.y)));
                m->Entries["boundary"] = Value::MakeObject(boundary);
                list->Elements.push_back(Value::MakeObject(m));
            }
            return Value::MakeObject(list);
        }, 0);
        // ARRaycast(screenX, screenY) -> {point, normal, plane, distance} | null (screen pixel, top-left
        // origin)
        vm->DefineNative("ARRaycast", [](int argc, Value* args) -> Value {
            ARCore::HitResult hit;
            if (!ARCore::Raycast(Num(argc, args, 0), Num(argc, args, 1), hit))
                return Value::MakeNull();
            auto* m = new CQSMapObject();
            m->Entries["point"] = Vec3(hit.Point);
            m->Entries["normal"] = Vec3(hit.Normal);
            m->Entries["plane"] = Value::MakeString(std::to_string(hit.PlaneId));
            m->Entries["distance"] = Value::MakeFloat(hit.Distance);
            return Value::MakeObject(m);
        }, 2);
        // ARRaycastSurface(x, y, z, dx, dy, dz, reach = 8) -> {point, normal, plane, distance, floor, found, stands} | null (a ray of the world, e.g. ScreenPointToRay)
        vm->DefineNative("ARRaycastSurface", [](int argc, Value* args) -> Value {
            ARCore::HitResult hit;
            if (!ARCore::RaycastSurface({ Num(argc, args, 0), Num(argc, args, 1), Num(argc, args, 2) }, { Num(argc, args, 3), Num(argc, args, 4), Num(argc, args, 5) },
                                        Num(argc, args, 6, 8.0f), hit))
                return Value::MakeNull();
            auto* m = new CQSMapObject();
            m->Entries["point"] = Vec3(hit.Point);
            m->Entries["normal"] = Vec3(hit.Normal);
            m->Entries["plane"] = hit.PlaneId ? Value::MakeString(std::to_string(hit.PlaneId)) : Value::MakeNull();
            m->Entries["distance"] = Value::MakeFloat(hit.Distance);
            m->Entries["floor"] = Value::MakeBool(hit.Floor);
            m->Entries["found"] = Value::MakeBool(hit.Found);
            constexpr const char* kStands[] = { "", "Floor", "Raised" };
            m->Entries["stands"] = Value::MakeString(kStands[(int)hit.Stands]);
            return Value::MakeObject(m);
        }, -1);
        // XRHaptic(hand, amplitude 0..1, seconds): controller vibration
        vm->DefineNative("XRHaptic", [](int argc, Value* args) -> Value {
            if (!OpenXR::IsRunning()) return Value::MakeBool(false);
            OpenXR::Haptic(xrHand(argc, args, 0), Num(argc, args, 1, 0.5f), Num(argc, args, 2, 0.1f));
            return Value::MakeBool(true);
        }, 3);
        vm->DefineNative("AudioSetEntityVolume", [](int argc, Value* args) -> Value {
            auto* asc = argc >= 2 ? Get<AudioSourceComponent>(Target(args[0])) : nullptr;
            if (!asc) return Value::MakeBool(false);
            asc->Volume = std::max(0.0f, Num(argc, args, 1, 1.0f));
            return Value::MakeBool(true);
        }, 2);
        vm->DefineNative("AudioSetEntityPitch", [](int argc, Value* args) -> Value {
            auto* asc = argc >= 2 ? Get<AudioSourceComponent>(Target(args[0])) : nullptr;
            if (!asc) return Value::MakeBool(false);
            asc->Pitch = std::clamp(Num(argc, args, 1, 1.0f), 0.05f, 8.0f);
            return Value::MakeBool(true);
        }, 2);

        // Mixer groups (a settings menu: music / effect sliders). The values are linear (1 = 0 dB); reverted when the game
        // ends
        vm->DefineNative("AudioSetGroupVolume", [](int argc, Value* args) -> Value {
            MixerGroup* g = argc >= 2 ? AudioMixer::Get().FindGroup(Text(args[0])) : nullptr;
            if (!g) return Value::MakeBool(false);
            g->VolumeDb = std::clamp(AudioMixer::LinearToDb(std::max(0.0f, Num(argc, args, 1, 1.0f))), -80.0f, 20.0f);
            return Value::MakeBool(true);
        }, 2);
        vm->DefineNative("AudioGetGroupVolume", [](int argc, Value* args) -> Value {
            MixerGroup* g = argc >= 1 ? AudioMixer::Get().FindGroup(Text(args[0])) : nullptr;
            return Value::MakeFloat(g ? AudioMixer::DbToLinear(g->VolumeDb) : 0.0f);
        }, 1);
        vm->DefineNative("AudioSetGroupMute", [](int argc, Value* args) -> Value {
            MixerGroup* g = argc >= 2 ? AudioMixer::Get().FindGroup(Text(args[0])) : nullptr;
            if (!g) return Value::MakeBool(false);
            g->Mute = Truthy(args[1]);
            return Value::MakeBool(true);
        }, 2);
        vm->DefineNative("AudioApplySnapshot", [](int argc, Value* args) -> Value {
            if (argc < 1) return Value::MakeBool(false);
            AudioMixer::Get().ApplySnapshot(Text(args[0]), Num(argc, args, 1, 0.5f));
            return Value::MakeBool(true);
        }, -1);

        // ================================================================ PlayerPrefs
        vm->DefineNative("PrefsSetInt", [](int argc, Value* args) -> Value {
            if (argc < 2) return Value::MakeNull();
            PlayerPrefs::SetInt(Text(args[0]), args[1].IsInt() ? args[1].AsInt() : (int64_t)std::llround(args[1].ToNumber()));
            return Value::MakeNull();
        }, 2);
        vm->DefineNative("PrefsGetInt", [](int argc, Value* args) -> Value {
            if (argc < 1) return Value::MakeInt(0);
            const int64_t def = argc > 1 && args[1].IsNumber() ? (args[1].IsInt() ? args[1].AsInt() : (int64_t)args[1].ToNumber()) : 0;
            return Value::MakeInt(PlayerPrefs::GetInt(Text(args[0]), def));
        }, -1);
        vm->DefineNative("PrefsSetFloat", [](int argc, Value* args) -> Value {
            if (argc >= 2) PlayerPrefs::SetFloat(Text(args[0]), args[1].ToNumber());
            return Value::MakeNull();
        }, 2);
        vm->DefineNative("PrefsGetFloat", [](int argc, Value* args) -> Value {
            if (argc < 1) return Value::MakeFloat(0.0);
            return Value::MakeFloat(PlayerPrefs::GetFloat(Text(args[0]), argc > 1 && args[1].IsNumber() ? args[1].ToNumber() : 0.0));
        }, -1);
        vm->DefineNative("PrefsSetString", [](int argc, Value* args) -> Value {
            if (argc >= 2) PlayerPrefs::SetString(Text(args[0]), Text(args[1]));
            return Value::MakeNull();
        }, 2);
        vm->DefineNative("PrefsGetString", [](int argc, Value* args) -> Value {
            if (argc < 1) return Value::MakeString("");
            return Value::MakeString(PlayerPrefs::GetString(Text(args[0]), argc > 1 ? Text(args[1]) : std::string()));
        }, -1);
        vm->DefineNative("PrefsHasKey", [](int argc, Value* args) -> Value {
            return Value::MakeBool(argc > 0 && PlayerPrefs::HasKey(Text(args[0])));
        }, 1);
        vm->DefineNative("PrefsDeleteKey", [](int argc, Value* args) -> Value {
            if (argc > 0) PlayerPrefs::DeleteKey(Text(args[0]));
            return Value::MakeNull();
        }, 1);
        vm->DefineNative("PrefsDeleteAll", [](int, Value*) -> Value {
            PlayerPrefs::DeleteAll();
            return Value::MakeNull();
        }, 0);
        vm->DefineNative("PrefsSave", [](int, Value*) -> Value {
            return Value::MakeBool(PlayerPrefs::Save());
        }, 0);
        vm->DefineNative("GetPersistentDataPath", [](int, Value*) -> Value {
            return Value::MakeString(PlayerPrefs::GetPersistentDataPath());
        }, 0);

        // ================================================================ Texture Streaming (Unity StreamingController / Texture)
        // StreamingSetPreloading(camera, seconds): load the camera's textures before it is drawn (e.g. before a camera cut)
        vm->DefineNative("StreamingSetPreloading", [](int argc, Value* args) -> Value {
            Entity e = TargetArg(argc, args, 0);
            if (!e || !e.HasComponent<StreamingControllerComponent>()) return Value::MakeBool(false);
            e.GetComponent<StreamingControllerComponent>().PreloadTimeLeft = std::max(0.0f, Num(argc, args, 1, 0.0f));
            return Value::MakeBool(true);
        }, -1);
        vm->DefineNative("StreamingIsPreloading", [](int argc, Value* args) -> Value {
            Entity e = TargetArg(argc, args, 0);
            if (!e || !e.HasComponent<StreamingControllerComponent>()) return Value::MakeBool(false);
            return Value::MakeBool(e.GetComponent<StreamingControllerComponent>().PreloadTimeLeft > 0.0f && TextureStreaming::PendingCount() > 0);
        }, -1);
        vm->DefineNative("TextureStreamingInfo", [](int, Value*) -> Value {
            const TextureStreaming::Stats st = TextureStreaming::GetStats();
            auto* m = new CQSMapObject();
            m->Entries["enabled"] = Value::MakeBool(st.Enabled);
            m->Entries["streamingTextures"] = Value::MakeInt(st.StreamingTextures);
            m->Entries["pending"] = Value::MakeInt(st.PendingLoads);
            m->Entries["streamingMB"] = Value::MakeFloat(st.StreamingMB);
            m->Entries["desiredMB"] = Value::MakeFloat(st.DesiredMB);
            m->Entries["totalMB"] = Value::MakeFloat(st.TotalMB);
            m->Entries["budgetMB"] = Value::MakeFloat(st.BudgetMB);
            return Value::MakeObject(m);
        }, 0);

        // ================================================================ Localisation (Godot tr / tr_n / TranslationServer)
        auto str = [](int argc, Value* args, int i) -> std::string {
            return argc > i && !args[i].IsNull() ? args[i].ToString() : std::string();
        };
        vm->DefineNative("Tr", [str](int argc, Value* args) -> Value {
            return Value::MakeString(Localization::Translate(str(argc, args, 0), str(argc, args, 1)));
        }, -1);
        vm->DefineNative("TrN", [str](int argc, Value* args) -> Value {
            const int64_t n = argc > 2 ? (int64_t)args[2].ToNumber() : 1;
            return Value::MakeString(Localization::TranslatePlural(str(argc, args, 0), str(argc, args, 1), n, str(argc, args, 3)));
        }, -1);
        vm->DefineNative("SetLocale", [str](int argc, Value* args) -> Value {
            Localization::SetLocale(str(argc, args, 0));
            return Value::MakeString(Localization::GetLocale());
        }, 1);
        vm->DefineNative("GetLocale", [](int, Value*) -> Value { return Value::MakeString(Localization::GetLocale()); }, 0);
        vm->DefineNative("GetLoadedLocales", [](int, Value*) -> Value {
            auto* list = new CQSListObject();
            for (const auto& l : Localization::GetLoadedLocales())
                list->Elements.push_back(Value::MakeString(l));
            return Value::MakeObject(list);
        }, 0);
        vm->DefineNative("GetSystemLocale", [](int, Value*) -> Value { return Value::MakeString(Localization::SystemLocale()); }, 0);
    }
}
