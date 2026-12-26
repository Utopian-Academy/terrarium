// Terrarium plugin UI: watch the vat that's playing your synth.
//
// The DSP renders the world 1px-per-cell into its frame bridge after each sim
// tick (see TerrariumShared.hpp); this UI uploads that frame as a texture and
// scales it to the window with nearest-neighbour, same look as terrarium-pico.
#include "DistrhoUI.hpp"
#include "OpenGL.hpp"

#include "TerrariumShared.hpp"
#include "terrarium_core.hpp"

#include <cstring>

START_NAMESPACE_DISTRHO

#if DISTRHO_PLUGIN_WANT_DIRECT_ACCESS
std::shared_ptr<TerrariumInstanceView> acquireTerrariumEditorView(void* instance);
#endif
class TerrariumUI : public UI {
public:
  TerrariumUI() : UI(W * 3, H * 3)
#if DISTRHO_PLUGIN_WANT_DIRECT_ACCESS
    , editor_(acquireTerrariumEditorView(getPluginInstancePointer()))
#endif
  {
    setGeometryConstraints(W, H, true);  // keep the world's aspect
    local_.resize((size_t)W * H, 0xFF000000u);
#if !DISTRHO_PLUGIN_WANT_DIRECT_ACCESS
    seen_=g_terrariumView.sequence.load(std::memory_order_acquire);
    g_terrariumView.viewers.fetch_add(1, std::memory_order_release);
#endif
  }

  ~TerrariumUI() override {
#if !DISTRHO_PLUGIN_WANT_DIRECT_ACCESS
    g_terrariumView.viewers.fetch_sub(1, std::memory_order_release);
#endif
    if (tex_ != 0) glDeleteTextures(1, &tex_);
  }

protected:
  void parameterChanged(uint32_t, float) override {}

  void uiIdle() override {
    // Repaint only when the sim actually ticked (tps is 1..30, not 60fps).
#if DISTRHO_PLUGIN_WANT_DIRECT_ACCESS
    const bool alive=editor_.alive();
    if (alive!=aliveSeen_ || (alive&&editor_.generation()!=seen_)) repaint();
#else
    const auto owner=g_terrariumView.displayOwner();
    if (owner!=ownerSeen_ ||
        (owner!=0 && g_terrariumView.sequence.load(std::memory_order_acquire)!=seen_)) repaint();
#endif
  }

  void onDisplay() override {
    // Grab a complete new generation; initial texture is allocated once.
#if DISTRHO_PLUGIN_WANT_DIRECT_ACCESS
    const bool alive=editor_.alive();
    bool changed=false;
    if(alive) changed=editor_.copyIfNew(local_,seen_);
    else if(aliveSeen_){
      std::fill(local_.begin(),local_.end(),0xFF000000u);
      changed=true;
    }
    aliveSeen_=alive;
#else
    // The legacy bridge has no UI-instance identifier. Never display
    // another instrument's world when multiple instruments exist.
    const auto owner=g_terrariumView.displayOwner();
    bool changed=false;
    if (owner!=ownerSeen_) {
      std::fill(local_.begin(),local_.end(),0xFF000000u);
      changed=true;
      // First editor frame may pick up a valid current owner's image.
      seen_=0;
    }
    if (owner!=0)
      changed=g_terrariumView.copyIfNew(local_,seen_,owner)||changed;
    ownerSeen_=owner;
#endif
    if (tex_ == 0) {
      glGenTextures(1, &tex_);
      glBindTexture(GL_TEXTURE_2D, tex_);
      // Nearest: crisp cells, exactly like the pico build.
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
      glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
      glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
      glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA,W,H,0,GL_RGBA,
                   GL_UNSIGNED_BYTE,local_.data());
    } else {
      glBindTexture(GL_TEXTURE_2D, tex_);
      if(changed){
        glPixelStorei(GL_UNPACK_ALIGNMENT,4);
        glTexSubImage2D(GL_TEXTURE_2D,0,0,0,W,H,GL_RGBA,
                        GL_UNSIGNED_BYTE,local_.data());
      }
    }

    const float uiW = (float)getWidth();
    const float uiH = (float)getHeight();

    glEnable(GL_TEXTURE_2D);
    glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
    glBegin(GL_QUADS);
    glTexCoord2f(0.0f, 0.0f); glVertex2f(0.0f, 0.0f);
    glTexCoord2f(1.0f, 0.0f); glVertex2f(uiW, 0.0f);
    glTexCoord2f(1.0f, 1.0f); glVertex2f(uiW, uiH);
    glTexCoord2f(0.0f, 1.0f); glVertex2f(0.0f, uiH);
    glEnd();
    glDisable(GL_TEXTURE_2D);
  }

private:
  GLuint tex_ = 0;
  uint32_t seen_ = 0;
#if DISTRHO_PLUGIN_WANT_DIRECT_ACCESS
  TerrariumEditorLease editor_;
  bool aliveSeen_=false;
#else
  uint32_t ownerSeen_=0;
#endif
  std::vector<uint32_t> local_;

  DISTRHO_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(TerrariumUI)
};

UI* createUI() { return new TerrariumUI(); }

END_NAMESPACE_DISTRHO
