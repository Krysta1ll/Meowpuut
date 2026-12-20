//! 「回家」, the New Year flight, for the rooms: Core's `meowpuut-voyage` says where the flight is now and what lies over the
//! sky; the page draws the sky itself with the crate's own shader (`src/rooms/flight.ts`).

use chrono::{Datelike, Local, Timelike};
use meowpuut_voyage::{shader, Layout, Moment, Rect, Voyage};
use serde::Deserialize;
use tauri::ipc::Response;

#[derive(Deserialize)]
pub struct FlightAsk {
    /// The picture in pixels, one to a grid cell.
    pub w: u16,
    pub h: u16,
    /// The cats looking over the lower edge, as in the candidate window.
    pub cats: bool,
}

/// The sky's fragment shader (GLSL ES 3.00).
#[tauri::command]
pub fn flight_shader() -> &'static str {
    shader::GLES.trim_end_matches('\0')
}

/// The picture of this minute: the shader's uniforms (27 × 4 little-endian `f32`), then what lies over the sky, as straight
/// RGBA from the top left.
#[tauri::command]
pub fn flight_picture(ask: FlightAsk) -> Result<Response, String> {
    let now = Local::now();
    let moment = Moment { year: now.year(), month: now.month(), day: now.day(), second: f64::from(now.num_seconds_from_midnight()) };
    picture(&ask, moment).map(Response::new).ok_or_else(|| "no such size".to_owned())
}

fn picture(ask: &FlightAsk, moment: Moment) -> Option<Vec<u8>> {
    if ask.w > 1024 || ask.h > 1024 {
        return None;
    }
    let (width, height) = (f32::from(ask.w), f32::from(ask.h));
    // No keys here: the bar is the lower edge, and the cats look over it.
    let bar = Rect { x: 0.0, y: height, w: width, h: 0.0 };
    let mut voyage = Voyage::new(&Layout { width, height, cell: 1.0, bar, space: Rect::default(), text: &[], count: None })?;
    voyage.set_cats(ask.cats);
    let frame = voyage.step(moment);
    let mut out: Vec<u8> = frame.uniforms.iter().flatten().flat_map(|v| v.to_le_bytes()).collect();
    out.extend(frame.paper.iter().flat_map(|&[r, g, b, a]| {
        let straight = |v: u8| if a == 0 { 0 } else { (u16::from(v) * 255 / u16::from(a)).min(255) as u8 };
        [straight(r), straight(g), straight(b), a]
    }));
    Some(out)
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn the_picture_is_the_uniforms_and_the_paper() {
        let moment = Moment { year: 2026, month: 12, day: 30, second: 43_200.0 };
        let with = picture(&FlightAsk { w: 84, h: 38, cats: true }, moment).unwrap();
        let without = picture(&FlightAsk { w: 84, h: 38, cats: false }, moment).unwrap();
        assert_eq!(with.len(), 27 * 16 + 84 * 38 * 4);
        let drawn = |p: &[u8]| p[27 * 16..].chunks(4).filter(|c| c[3] > 0).count();
        assert!(drawn(&with) > drawn(&without));
        assert!(picture(&FlightAsk { w: 0, h: 38, cats: true }, moment).is_none());
    }
}
