#pragma once

#include <filesystem>
#include <string>

// Android release key (47, Unity's Keystore Manager): creates an RSA 2048 keystore with the JDK keytool. The password is never
// written to disk or to the command line (keytool -storepass:env); it is passed with CQ_ANDROID_KEYSTORE_PASS during the build
namespace Conqueror::Editor::AndroidSigning
{
    bool CreateKeystore(const std::filesystem::path& file, const std::string& alias, const std::string& password, const std::string& owner,
                        int years, std::string& error);
    // android_keystore create <dosya> <takma ad> <parola> | use <dosya> <takma ad>
    void RegisterAutomation();
}
