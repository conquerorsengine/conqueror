#pragma once

#include "Core/Base/Base.h"

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace YAML { class Emitter; class Node; }
namespace Conqueror { class Texture2D; }

// Localisation (Godot TranslationServer, Unity Localization string tables): the translation files (CSV: the first row "keys,en,tr,de", the
// following rows a key and its translations; gettext PO: msgid -> msgstr per language, the msgctxt context, msgid_plural + Plural-Forms
// plurals) are listed in Project Settings > Localization. The game picks the language closest to the system language (or the Locale
// setting): "tr" if there is no "tr_TR", otherwise Fallback. UI Text, Text Renderer and Dropdown (Auto Translate) show the translation if
// the text is a key; scripts translate with Tr / TrN and change the language with SetLocale. Remaps: another file of a texture / sound /
// font per language (Godot Localization > Remaps). Pseudolocalisation: shows the texts accented / lengthened / reversed to find
// untranslated or overflowing text (as in Godot)
namespace Conqueror
{
    struct LocalizationRemap
    {
        std::string Resource;                                        // the project-relative original file ("Assets/UI/flag.png")
        std::vector<std::pair<std::string, std::string>> Locales;    // language -> the file to use in that language (project-relative)
    };

    struct PseudolocalizationSettings
    {
        bool Enabled = false;
        bool Accents = true;            // replace the letters with accented look-alikes (font coverage)
        bool DoubleVowels = false;      // double the vowels (longer languages)
        bool FakeBiDi = false;          // mimic right-to-left languages (characters in reverse order)
        bool Override = false;          // turn all letters into '*' (untranslated fixed texts show at once)
        float ExpansionRatio = 0.0f;    // lengthen the text by this ratio (to catch translation overflows, e.g. 0.3)
        std::string Prefix = "[";
        std::string Suffix = "]";
        bool SkipPlaceholders = true;   // do not touch placeholders like %s, %d, {0}
    };

    struct LocalizationSettings
    {
        std::vector<std::string> Translations;   // project-relative .csv / .po
        std::string Locale;                      // empty: the system language
        std::string Fallback = "en";             // if no translation is found
        std::string TestLocale;                  // the preview language in the editor and in Play (empty: the Locale rule)
        std::vector<std::string> LocaleFilter;   // if not empty, only these languages can be chosen
        std::vector<LocalizationRemap> Remaps;
        PseudolocalizationSettings Pseudo;
        std::vector<std::string> POTFiles;       // the scenes / scripts to scan for POT generation (empty: all under Assets)
    };

    namespace Localization
    {
        CQ_API LocalizationSettings& Settings();
        // (Re)load the translation files and choose the language
        CQ_API void Reload();
        // The key's translation in this language; otherwise the key itself (the transformed form if
        // pseudolocalisation is on)
        CQ_API const std::string& Translate(const std::string& key);
        CQ_API const std::string& Translate(const std::string& key, const std::string& context);
        // Plural: the form is chosen with the language's plural rule (PO Plural-Forms) by n; without a translation n
        // == 1 ? key : pluralKey
        CQ_API const std::string& TranslatePlural(const std::string& key, const std::string& pluralKey, int64_t n, const std::string& context = {});
        // The active language (e.g. "tr" or "pt_BR"); changing the language updates all texts on the next
        // draw
        CQ_API void SetLocale(const std::string& locale);
        CQ_API const std::string& GetLocale();
        CQ_API std::vector<std::string> GetLoadedLocales();
        CQ_API int GetKeyCount();
        CQ_API uint64_t GetVersion();          // increases every time the language / translations / settings change
        // The operating system's language ("tr_TR", "en_US" ...)
        CQ_API std::string SystemLocale();
        // The pseudolocalisation settings changed (the cache is cleared)
        CQ_API void PseudolocalizationChanged();
        CQ_API std::string Pseudolocalize(const std::string& text);

        // Remaps: while active (in the game, during Play in the editor) the file path is turned into the active language's
        // counterpart; returned as is otherwise
        CQ_API void SetRemapsActive(bool active);
        CQ_API bool RemapsActive();
        CQ_API std::string Remap(const std::string& path);
        // Reloads in place those loaded textures that have a counterpart for the language (when the language changes,
        // at the start / end of Play)
        CQ_API void ApplyTextureRemaps();
        // A newly loaded texture: if Remaps is active and the language has a counterpart, it is
        // loaded from the counterpart at once
        CQ_API void OnTextureLoaded(Texture2D& texture);

        // POT (translation template): the texts to translate in the scenes (UI Text, Text Renderer, Dropdown options) and the
        // Tr("...") / TrN("...", "...", n) calls in the scripts; if files is empty the project's Assets folder is scanned. The
        // number of entries written (-1: error)
        CQ_API int GeneratePOT(const std::string& outPath, const std::vector<std::string>& files = {});

        // Project settings
        CQ_API void Serialize(YAML::Emitter& out);
        CQ_API void Deserialize(const YAML::Node& node);
        CQ_API void ResetToDefaults();
    }
}
