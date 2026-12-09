// The Conqueror Engine HAP entry ability: a single window, the content pages/Index (a full-window XComponent + the engine module)
import { AbilityConstant, UIAbility, Want } from '@kit.AbilityKit';
import { hilog } from '@kit.PerformanceAnalysisKit';
import { window } from '@kit.ArkUI';
import { BusinessError } from '@kit.BasicServicesKit';
import engine from 'lib@CQ_LIBRARY@.so';

const DOMAIN = 0x3C51;
const TAG = 'Conqueror';

export default class EntryAbility extends UIAbility {
  onCreate(want: Want, launchParam: AbilityConstant.LaunchParam): void {
    hilog.info(DOMAIN, TAG, 'EntryAbility onCreate');
  }

  onWindowStageCreate(windowStage: window.WindowStage): void {
    windowStage.loadContent('pages/Index', (err: BusinessError) => {
      if (err.code) {
        hilog.error(DOMAIN, TAG, 'Failed to load the content: %{public}s', JSON.stringify(err));
      }
    });
  }

  // 2in1 (PC): the window's close button. The engine runs its own shutdown flow (the editor asks about unsaved changes);
  // when the engine ends Index.ets calls terminateSelf with the "quit" request
  onPrepareToTerminate(): boolean {
    engine.requestClose();
    return true;
  }

  onDestroy(): void {
    engine.destroy();
  }
}
