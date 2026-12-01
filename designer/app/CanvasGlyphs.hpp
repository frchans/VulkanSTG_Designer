#pragma once

// =============================================================================
// CanvasGlyphs — the transport (playback) button icons under the canvas.
//
// THIS IS THE ONE PLACE TO CHANGE THE PLAY / REWIND / STEP ICONS.
//
// Each constant is a plain UTF-8 string holding one Unicode glyph; the QToolButtons
// in the canvas footer (MainWindow::createCanvasFooter) and the play/pause swap in
// MainWindow::updateCanvasHeader() read them from here. Replace the text between
// the quotes with any glyph and rebuild — no layout or logic changes are needed.
//
// Handy alternatives (copy one into a constant below):
//
//   rewind / restart :  ↺ U+21BA   ⟲ U+27F2   ⏮ U+23EE   ⏪ U+23EA   ◀◀
//   play             :  ▶ U+25B6   ⏵ U+23F5   ▸ U+25B8    ►  U+25BA
//   pause            :  ❚❚ U+275A U+275A     ⏸ U+23F8   ▮▮   ‖
//   step / fast-fwd  :  ⏭ U+23ED   ⏩ U+23E9   ⏵| U+23F5|  »»
//
// Text glyphs keep the button outlined by QSS (#canvasFooter QToolButton); if you
// prefer real artwork, replace the QToolButton text with a QIcon and set an
// objectName per button in MainWindow::createCanvasFooter — the object names are
// canvasRestart / canvasPlayPause / canvasStep (styled in resources/themes/*.qss).
// =============================================================================

namespace vstg::designer::glyphs
{
    // ↺  "back to the beginning" (rewind)
    inline constexpr char kRewindGlyph[] = "\u21BA";
    // ▶  play
    inline constexpr char kPlayGlyph[] = "\u25B6";
    // ❚❚ pause (two U+275A glyphs, drawn while the preview is playing)
    inline constexpr char kPauseGlyph[] = "\u275A\u275A";
    // ⏭  step one tick forward (fast-forward)
    inline constexpr char kStepGlyph[] = "\u23ED";
} // namespace vstg::designer::glyphs
