// script_languages: start and update of a Rust script reach the engine, the field has its value
use crate::conqueror::*;
use crate::nativebridge::*;

script! {
    pub struct LangProbe {
        wanted: i32 = 5,
        ticks: i32 = 0,
    }
}

impl Script for LangProbe {
    fn start(&mut self) {
        cq!(CreateEntity, "Probe_Start");
    }

    fn update(&mut self, _dt: f32) {
        self.ticks += 1;
        if self.ticks == self.wanted {
            cq!(CreateEntity, "Probe_Update");
        }
    }
}
