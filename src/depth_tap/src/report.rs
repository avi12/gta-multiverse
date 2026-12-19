//! Says in a log what each depth image looked like, so that the rule picking
//! the scene's can be checked against the game.

use std::fmt::Write as _;
use std::io::Write as _;
use std::sync::{Mutex, PoisonError};

use crate::share::{HEIGHT, WIDTH};

/// Points each way that are looked at.
const PROBES: usize = 8;
/// Enough to see every pass a few times over, and no more.
const MOST_LINES: usize = 200;

static SEEN: Mutex<Vec<(usize, bool)>> = Mutex::new(Vec::new());

/// Logs an image the first time it gets each verdict.
pub(crate) fn image(source: usize, sample: &dyn Fn(usize, usize) -> f32, is_scene: bool) {
    {
        let mut seen = SEEN.lock().unwrap_or_else(PoisonError::into_inner);
        if seen.contains(&(source, is_scene)) || seen.len() >= MOST_LINES {
            return;
        }
        seen.push((source, is_scene));
    }
    let mut line = format!("{source:x} scene={is_scene}");
    for row in 0..PROBES {
        line.push('\n');
        for column in 0..PROBES {
            let x = column * WIDTH / PROBES + WIDTH / PROBES / 2;
            let y = row * HEIGHT / PROBES + HEIGHT / PROBES / 2;
            if write!(line, " {:.5}", sample(x, y)).is_err() {
                return;
            }
        }
    }
    let path = std::env::temp_dir().join("multiverse_depth_tap.log");
    let opened = std::fs::OpenOptions::new()
        .create(true)
        .append(true)
        .open(path);
    if let Ok(mut file) = opened {
        // A report that cannot be written has nowhere else to go.
        drop(writeln!(file, "{line}"));
    }
}
