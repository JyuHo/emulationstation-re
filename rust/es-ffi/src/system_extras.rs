//! What the view of the systems draws.

use crate::list::List;
use crate::text::Text;
use es_utils::geometry::Transform;
use es_utils::system_extras::{Area, Drawing, Extra, Kind, Layered, Scene, Step};
use es_utils::system_stage::Stage;
use std::ffi::c_void;

/// `EsExtra` of `es_rust_systems.h`.
#[repr(C)]
pub struct ExtraShown {
    value: Text,
    layer: f32,
    kind: Kind,
    is_static: bool,
    is_background: bool,
    is_wall: bool,
}

/// The extras of a system that can be seen.
#[repr(C)]
pub struct SystemExtras {
    system: i32,
    extras: List<ExtraShown>,
}

#[repr(u8)]
enum StepKind {
    Clip,
    EndOfClip,
    Extra,
    Backgrounds,
    Carousel,
    Information,
}

#[repr(C)]
pub struct DrawnStep {
    place: Transform,
    area: Area,
    system: usize,
    extra: usize,
    opacity: f32,
    kind: StepKind,
}

impl From<Step> for DrawnStep {
    fn from(step: Step) -> Self {
        let empty = |kind| Self {
            place: Transform::IDENTITY,
            area: [0; 4],
            system: 0,
            extra: 0,
            opacity: 1.0,
            kind,
        };
        match step {
            Step::Clip(area) => Self {
                area,
                ..empty(StepKind::Clip)
            },
            Step::EndOfClip => empty(StepKind::EndOfClip),
            Step::Extra {
                system,
                extra,
                place,
                opacity,
            } => Self {
                place,
                area: [0; 4],
                system,
                extra,
                opacity,
                kind: StepKind::Extra,
            },
            Step::Backgrounds => empty(StepKind::Backgrounds),
            Step::Carousel => empty(StepKind::Carousel),
            Step::Information => empty(StepKind::Information),
        }
    }
}

/// Gives what is drawn, in its order.
///
/// # Safety
/// The lists and their texts are valid, and the functions accept what they are given.
#[no_mangle]
pub unsafe extern "C" fn es_systems_draw(
    stage: &Stage,
    scene: &Scene,
    systems: List<SystemExtras>,
    is_seen: unsafe extern "C" fn(place: &Transform, size: &[f32; 2]) -> bool,
    out: *mut c_void,
    add: unsafe extern "C" fn(out: *mut c_void, step: &DrawnStep),
) {
    // SAFETY: guaranteed by the caller
    let systems = unsafe { systems.get() }.iter();
    let systems: Vec<_> = systems
        .map(|system| {
            // SAFETY: guaranteed by the caller
            let extras = unsafe { system.extras.get() }.iter().map(|extra| Layered {
                extra: Extra {
                    // SAFETY: guaranteed by the caller
                    value: unsafe { extra.value.get() },
                    kind: extra.kind,
                    is_out: false,
                    is_static: extra.is_static,
                    is_background: extra.is_background,
                    is_wall: extra.is_wall,
                },
                layer: extra.layer,
            });
            (system.system, extras.collect::<Vec<_>>())
        })
        .collect();
    let drawing = Drawing {
        scene: *scene,
        seen: stage.seen,
        extras_of: &|system| {
            let found = systems.iter().find(|(other, _)| *other == system);
            found.map_or(&[], |(_, extras)| extras)
        },
        // SAFETY: guaranteed by the caller
        is_seen: &|place| {
            // SAFETY: the callback only reads the place and the size.
            unsafe { is_seen(place, &scene.size) }
        },
    };
    for step in drawing.steps() {
        // SAFETY: guaranteed by the caller
        unsafe { add(out, &step.into()) };
    }
}
