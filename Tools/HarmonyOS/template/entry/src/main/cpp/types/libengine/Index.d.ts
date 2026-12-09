// The Conqueror Engine NAPI module (Engine/src/Platform/OHOS/OHOSModule.cpp)
import { resourceManager } from '@kit.LocalizationKit';

// The app folders and the HAP resource manager (the rawfile contents are extracted to filesDir on the engine thread)
export const setup: (resources: resourceManager.ResourceManager, filesDir: string, cacheDir: string, tempDir: string) => void;
// Starts the engine thread (once); args: the desktop command line arguments (e.g. the project folder)
export const start: (args: string[]) => void;
// The engine's requests: "cursor" (shape name / "hidden"), "openUrl" (address), "pick" (JSON), "title", "quit" (exit code)
export const setHostCallback: (callback: (kind: string, payload: string) => void) => void;
// The document picker's result (paths empty if cancelled, error filled on an error)
export const pickerResult: (id: number, paths: string[], error: string) => void;
// Text from the input method (UTF-8)
export const insertText: (text: string) => void;
// The window is asked to close (the editor asks about unsaved changes)
export const requestClose: () => void;
// The app is terminating
export const destroy: () => void;
