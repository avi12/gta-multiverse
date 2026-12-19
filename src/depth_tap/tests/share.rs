//! A published frame can be read back from the shared block.

use multiverse_depth_tap::share;

#[test]
fn publishes_a_whole_frame() -> windows::core::Result<()> {
    let block = share::open()?;
    let (_, before) = block.last();
    block.publish(7, |_, _| 0.5);
    let (frame_id, after) = block.last();
    assert_eq!((frame_id, after - before), (7, 2));
    Ok(())
}
