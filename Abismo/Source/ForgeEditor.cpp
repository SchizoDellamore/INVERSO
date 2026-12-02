#include "ForgeEditor.h"
#include "DSP/ForgeGenerator.h"
#include <cmath>

using namespace inverso_abismo::forge;
namespace c = soft::colour;

namespace {
constexpr int designW = 1170, designH = 640;
const juce::Colour kickColour{0xffff7a3d}, snareColour{0xffff4f6d}, hatColour{0xff2fd6e8}, genColour{0xff9a6bff}, midiColour{0xff4f8bff};
constexpr double pictureRate = 24000.0;
constexpr Piece thePiece = InversoForgeProcessor::piece;

const char* const* shortNames() {
 static const char* names[] = {
  "VELOCITY", "VARIATION", "OUTPUT",
  "PITCH", "SWEEP", "SWEEP TIME", "BODY", "DECAY", "PUNCH", "CLICK", "CLICK TONE", "DRIVE TYPE", "DRIVE", "TONE", "LEVEL", "PAN",
  "PITCH", "DROP", "DROP TIME", "BODY", "BODY DECAY", "OVERTONE", "RATIO", "NOISE", "NOISE DECAY", "COLOUR", "NARROW", "SNAP", "DRIVE TYPE", "DRIVE", "TONE", "LEVEL", "PAN",
  "PITCH", "METAL", "BAND", "NARROW", "HIGH-PASS", "CLOSED", "OPEN", "SHAPE", "RING", "DRIVE", "TONE", "CLOSED LVL", "OPEN LVL", "PAN", "CHOKE",
  "KICK STYLE", "SNARE STYLE", "HAT STYLE", "LOCK KICK", "LOCK SNARE", "LOCK HAT", "MUTATE",
  "KICK", "SNARE", "CLOSED HAT", "OPEN HAT"};
 static_assert(sizeof(names) / sizeof(names[0]) == P::Count, "one short name per parameter");
 return names;
}

void caption(juce::Graphics& g, juce::Rectangle<float> r, const juce::String& left, const juce::String& right = {}) {
 g.setFont(soft::monoFont(10.f));
 g.setColour(c::screenMuted);
 g.drawText(left, r.withHeight(12.f), juce::Justification::topLeft);
 if (right.isNotEmpty()) g.drawText(right, r.withHeight(12.f), juce::Justification::topRight);
}

// The hit as a waveform: the lowest and highest sample of each column, on a square-root scale so that the tail can be
// seen next to the attack.
juce::Path waveform(const Hit& h, juce::Rectangle<float> area, double seconds) {
 juce::Path p;
 const int columns = std::max(2, juce::roundToInt(area.getWidth()));
 const auto total = static_cast<std::size_t>(seconds * pictureRate);
 if (h.l.empty()) return p;
 std::vector<float> top(static_cast<std::size_t>(columns)), bottom(static_cast<std::size_t>(columns));
 for (int x = 0; x < columns; ++x) {
  const auto from = static_cast<std::size_t>(static_cast<double>(x) / columns * static_cast<double>(total));
  const auto to = std::max(from + 1, static_cast<std::size_t>(static_cast<double>(x + 1) / columns * static_cast<double>(total)));
  float hi = 0.f, lo = 0.f;
  for (std::size_t i = from; i < to && i < h.l.size(); ++i) { const float s = (h.l[i] + h.r[i]) * .5f; hi = std::max(hi, s); lo = std::min(lo, s); }
  top[static_cast<std::size_t>(x)] = std::sqrt(hi); bottom[static_cast<std::size_t>(x)] = -std::sqrt(-lo);
 }
 const float mid = area.getCentreY(), half = area.getHeight() * .5f;
 p.startNewSubPath(area.getX(), mid - top[0] * half);
 for (int x = 1; x < columns; ++x) p.lineTo(area.getX() + static_cast<float>(x), mid - top[static_cast<std::size_t>(x)] * half);
 for (int x = columns - 1; x >= 0; --x) p.lineTo(area.getX() + static_cast<float>(x), mid - bottom[static_cast<std::size_t>(x)] * half);
 p.closeSubPath();
 return p;
}
void drawHit(juce::Graphics& g, juce::Rectangle<float> a, const Hit& h, double seconds, juce::Colour colour, float alpha = 1.f) {
 const auto path = waveform(h, a, seconds);
 g.setColour(colour.withAlpha(.16f * alpha));
 g.fillPath(path);
 g.setColour(colour.withAlpha(alpha));
 g.strokePath(path, juce::PathStrokeType(1.2f));
}
void drawAxis(juce::Graphics& g, juce::Rectangle<float> a, double seconds) {
 g.setColour(c::screenMuted.withAlpha(.25f));
 g.drawHorizontalLine(juce::roundToInt(a.getCentreY()), a.getX(), a.getRight());
 g.setFont(soft::monoFont(9.f));
 g.setColour(c::screenMuted);
 g.drawText(juce::String(juce::roundToInt(static_cast<float>(seconds * 1000.0))) + " ms", a.withTrimmedLeft(a.getWidth() - 70.f).withHeight(12.f).withY(a.getBottom() - 12.f), juce::Justification::bottomRight);
}
double lengthOf(const Hit& h, double most) { return std::clamp(static_cast<double>(h.l.size()) / pictureRate, .08, most); }
} // namespace

float InversoForgeEditor::value(int param) const {
 return processor.apvts.getRawParameterValue(specs()[static_cast<std::size_t>(param)].id)->load();
}

InversoForgeEditor::InversoForgeEditor(InversoForgeProcessor& p) : AudioProcessorEditor(&p), processor(p) {
 setLookAndFeel(&look);
 const bool kick = thePiece == Piece::Kick, snare = thePiece == Piece::Snare;
 body.title = juce::String("FORGE ") + pieceName(thePiece);
 body.subtitle = kick ? juce::String::fromUTF8("A KICK BUILT FROM SCRATCH   \xc2\xb7   PLAYS C1 (36)")
               : snare ? juce::String::fromUTF8("A SNARE BUILT FROM SCRATCH   \xc2\xb7   PLAYS D1 (38)")
                       : juce::String::fromUTF8("HI-HATS BUILT FROM SCRATCH   \xc2\xb7   F#1 CLOSED, A#1 OPEN");
 addAndMakeVisible(body);
 presets.getCount = [this] { return processor.getNumPrograms(); };
 presets.getCurrent = [this] { return processor.getCurrentProgram(); };
 presets.getName = [this](int i) { return processor.getProgramName(i); };
 presets.select = [this](int i) { processor.selectProgram(i); };
 presets.enableUserPresets(processor.apvts, juce::String("FORGE ") + pieceName(thePiece));
 body.addAndMakeVisible(presets);
 using Page = soft::Module::Page;
 auto add = [&](juce::String title, juce::Colour accent, std::vector<Page> pages, int screen, std::vector<int> choices) {
  modules.push_back(std::make_unique<soft::Module>(processor.apvts, specs().data(), shortNames(), title, accent, std::move(pages), screen, std::move(choices)));
  body.addAndMakeVisible(*modules.back());
 };
 if (kick)
  add("KICK", kickColour, {{"Pitch", {P::KTune, P::KSweep, P::KSweepTime, P::KBody}, {P::KTune}},
                           {"Punch", {P::KDecay, P::KPunch, P::KClick, P::KClickTone}, {P::KDecay}},
                           {"Drive", {P::KDriveType, P::KDrive, P::KTone, P::KLevel, P::KPan}, {P::KDrive}}}, 130, {});
 else if (snare)
  add("SNARE", snareColour, {{"Tone", {P::STune, P::SDrop, P::SDropTime, P::SBody, P::SBodyDecay, P::SOvertone, P::SRatio}, {P::STune}},
                             {"Noise", {P::SNoise, P::SNoiseDecay, P::SNoiseColor, P::SNoiseBand, P::SSnap}, {P::SNoise}},
                             {"Drive", {P::SDriveType, P::SDrive, P::STone, P::SLevel, P::SPan}, {P::SDrive}}}, 130, {});
 else
  add("HI-HATS", hatColour, {{"Metal", {P::HTune, P::HMetal, P::HFreq, P::HQ, P::HHighpass}, {P::HMetal}},
                             {"Decay", {P::HClosedDecay, P::HOpenDecay, P::HShape, P::HRing, P::HChoke}, {P::HClosedDecay}},
                             {"Drive", {P::HDrive, P::HTone, P::HClosedLevel, P::HOpenLevel, P::HPan}, {P::HDrive}}}, 130, {});
 const int styleParam = kick ? P::GenKickStyle : snare ? P::GenSnareStyle : P::GenHatStyle;
 add("GENERATOR", genColour, {{"Draw", {styleParam, P::MutateAmount, P::Variation}, {P::MutateAmount}}}, 0, {});
 if (kick) add("MIDI NOTE", midiColour, {{"Note", {P::KickNote}}}, 0, {});
 else if (snare) add("MIDI NOTE", midiColour, {{"Note", {P::SnareNote}}}, 0, {});
 else add("MIDI NOTES", midiColour, {{"Notes", {P::ClosedNote, P::OpenNote}}}, 0, {});
 master = std::make_unique<soft::Master>(processor.apvts, specs()[P::Output], &specs()[P::VelSens], juce::String("VELOCITY"), c::ink);
 body.addAndMakeVisible(*master);

 auto& voiceModule = *modules[0];
 auto setupPlay = [&](juce::TextButton& b, int voice, int width, const char* tip) {
  b.setTooltip(tip);
  b.setColour(juce::TextButton::textColourOffId, voiceModule.accent.darker(.3f));
  b.onClick = [this, voice] { processor.audition(voice); };
  voiceModule.addHeaderComponent(b, width);
 };
 if (kick) setupPlay(playButton, 0, 52, "Plays the kick once");
 else if (snare) setupPlay(playButton, 1, 52, "Plays the snare once");
 else { setupPlay(playOpen, 3, 54, "Plays the open hat once"); setupPlay(playClosed, 2, 66, "Plays the closed hat once"); }

 auto& midiModule = *modules[2];
 for (int voice = 3; voice >= 0; --voice) {   // (header buttons are placed from the right)
  const bool mine = (InversoForgeProcessor::voices & (1 << voice)) != 0;
  if (!mine) continue;
  auto& b = learn[static_cast<std::size_t>(voice)];
  b.setTooltip("LEARN: press this, then play the key you want for this sound");
  b.onClick = [this, voice] { processor.startLearn(voice); };
  midiModule.addHeaderComponent(b, voice >= 2 ? 72 : 60);
  if (!kick && !snare) b.setButtonText(voice == 2 ? "CLOSED" : "OPEN");
  if (kick || snare) b.setButtonText("LEARN");
 }

 auto setup = [&](juce::TextButton& b, const char* tip, std::function<void()> action) {
  b.setTooltip(tip);
  b.onClick = std::move(action);
  body.addAndMakeVisible(b);
 };
 setup(generateButton, "Draws a new sound in the style chosen and plays it (every GENERATE and MUTATE is kept: BACK returns it)", [this] { processor.generate(); });
 setup(mutateButton, "Moves the sound a little (how far: MUTATE)", [this] { processor.mutate(); });
 setup(back, "The previous sound", [this] { processor.goBack(); });
 setup(forward, "The next sound", [this] { processor.goForward(); });
 setup(exportButton, "Writes the sound as a 24-bit WAV file (to use in a sampler) and opens the folder", [this] {
  const auto folder = processor.exportSounds();
  if (folder == juce::File()) status = "EXPORT FAILED";
  else { status = juce::String("EXPORTED: ") + folder.getFileName(); folder.revealToUser(); }
  statusUntil = juce::Time::getMillisecondCounter() + 8000;
 });

 modules[0]->screen.draw = [this, kick, snare](juce::Graphics& g, juce::Rectangle<float> r, int) {
  const auto plot = r.withTrimmedTop(16.f).withTrimmedBottom(14.f);
  if (kick) {
   const double seconds = lengthOf(pictures[0], 1.4);
   caption(g, r, abismo_ui::formatValue(specs()[P::KTune], value(P::KTune)) + "  SWEEP " + abismo_ui::formatValue(specs()[P::KSweep], value(P::KSweep)),
           "DECAY " + abismo_ui::formatValue(specs()[P::KDecay], value(P::KDecay)));
   drawAxis(g, plot, seconds);
   drawHit(g, plot, pictures[0], seconds, kickColour);
  } else if (snare) {
   const double seconds = lengthOf(pictures[1], 1.0);
   caption(g, r, abismo_ui::formatValue(specs()[P::STune], value(P::STune)) + "  NOISE " + juce::String(juce::roundToInt(value(P::SNoise))) + "%",
           "SNAP " + juce::String(juce::roundToInt(value(P::SSnap))) + "%");
   drawAxis(g, plot, seconds);
   drawHit(g, plot, pictures[1], seconds, snareColour);
  } else {
   const double seconds = std::max(lengthOf(pictures[2], 1.0), std::min(1.0, lengthOf(pictures[3], 1.0)));
   caption(g, r, "METAL " + juce::String(juce::roundToInt(value(P::HMetal))) + "%  BAND " + abismo_ui::formatValue(specs()[P::HFreq], value(P::HFreq)), "CLOSED / OPEN");
   drawAxis(g, plot, seconds);
   drawHit(g, plot, pictures[3], seconds, hatColour.interpolatedWith(genColour, .5f), .75f);
   drawHit(g, plot, pictures[2], seconds, hatColour);
  }
 };
 setResizable(true, true);
 soft::sizeWindow(*this, juce::String("FORGE ") + pieceName(thePiece), designW, designH, 0.5f);
 redraw(true);
 startTimerHz(30);
}

InversoForgeEditor::~InversoForgeEditor() { setLookAndFeel(nullptr); }

void InversoForgeEditor::redraw(bool force) {
 const auto now = processor.currentValues();
 auto changed = [&](int from, int to) { for (int i = from; i <= to; ++i) if (!juce::exactlyEqual(now[static_cast<std::size_t>(i)], shown[static_cast<std::size_t>(i)])) return true; return false; };
 const bool all = force || !picturesValid;
 if (thePiece == Piece::Kick && (all || changed(P::KTune, P::KPan) || changed(P::Output, P::Output))) pictures[0] = renderHit(now, 0, pictureRate, 2.0, true);
 if (thePiece == Piece::Snare && (all || changed(P::STune, P::SPan) || changed(P::Output, P::Output))) pictures[1] = renderHit(now, 1, pictureRate, 1.4, true);
 if (thePiece == Piece::Hats && (all || changed(P::HTune, P::HChoke) || changed(P::Output, P::Output))) {
  pictures[2] = renderHit(now, 2, pictureRate, 1.2, true);
  pictures[3] = renderHit(now, 3, pictureRate, 1.2, true);
 }
 if (all || now != shown) modules[0]->screen.repaint();
 shown = now;
 picturesValid = true;
}

void InversoForgeEditor::timerCallback() {
 presets.refresh();
 processor.flushLearn();
 {
  const int learning = processor.learning();
  static const char* names[4] = {"KICK", "SNARE", "CLOSED", "OPEN"};
  for (int voice = 0; voice < 4; ++voice) {
   if (!(InversoForgeProcessor::voices & (1 << voice))) continue;
   const bool single = thePiece != Piece::Hats;
   const juce::String idle = single ? juce::String("LEARN") : juce::String(names[voice]);
   const juce::String text = learning == voice ? juce::String("PLAY A KEY") : idle;
   auto& b = learn[static_cast<std::size_t>(voice)];
   if (b.getButtonText() != text) b.setButtonText(text);
  }
 }
 redraw(false);
 back.setEnabled(processor.canGoBack());
 forward.setEnabled(processor.canGoForward());
 const bool showStatus = juce::Time::getMillisecondCounter() < statusUntil;
 master->setReadout(processor.outputPeak.load(), showStatus ? status : "VOICES " + juce::String(processor.voicesSounding.load()));
}

void InversoForgeEditor::resized() {
 body.setBounds(0, 0, designW, designH);
 body.setTransform(juce::AffineTransform::scale(static_cast<float>(getWidth()) / designW));
 soft::rememberWindow(*this, juce::String("FORGE ") + pieceName(thePiece), designW);
 presets.setBounds(designW / 2 - 230, 14, 460, 72);
 const int x0 = 10, y0 = 88, voiceW = 740, topH = 330, rowY = y0 + topH + 8, rowH = designH - rowY - 12;
 modules[0]->setBounds(x0, y0, voiceW, topH);
 modules[2]->setBounds(x0 + voiceW + 10, y0, 200, topH);
 modules[1]->setBounds(x0, rowY, 470, rowH);
 // the buttons of the generator beside its settings: three above two
 const int bx = x0 + 480, bw = (voiceW + 210 - 480) / 3 - 6, bh = (rowH - 14) / 2 - 4;
 juce::TextButton* row1[3] = {&generateButton, &mutateButton, &exportButton};
 juce::TextButton* row2[2] = {&back, &forward};
 for (int i = 0; i < 3; ++i) row1[i]->setBounds(bx + i * (bw + 8), rowY + 10, bw, bh);
 for (int i = 0; i < 2; ++i) row2[i]->setBounds(bx + i * (bw + 8), rowY + 18 + bh, bw, bh);
 master->setBounds(x0 + voiceW + 220, y0, designW - (x0 + voiceW + 220) - 10, topH + 8 + rowH);
}
