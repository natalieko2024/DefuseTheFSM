#pragma once

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

#include "Vtop.h"
#include "Vtop___024root.h"

namespace tb_assert {

// Must match HDL_parameters.sv and display_output.sv
struct DisplaySpec {
    static constexpr int CLK_DIV = 16;   // 48 MHz / 16 = 3 MHz DOTCLK
    static constexpr int HSYNC   = 20;
    static constexpr int HBP     = 22;
    static constexpr int HDAT    = 240;
    static constexpr int HFP     = 10;
    static constexpr int HTOTAL  = HSYNC + HBP + HDAT + HFP; // 292 DOTCLKs

    static constexpr int VSYNC   = 2;
    static constexpr int VBP     = 2;
    static constexpr int VDAT    = 320;
    static constexpr int VFP     = 4;
    static constexpr int VTOTAL  = VSYNC + VBP + VDAT + VFP; // 328 lines

    static constexpr size_t FRAME_PIXELS = static_cast<size_t>(HDAT) * VDAT; // 76,800
};

struct Failure {
    std::string check_name;
    uint64_t    cycle;
    std::string message;
};

// Base class for all modular verification checks
class VerificationCheck {
public:
    explicit VerificationCheck(std::string name, size_t max_logged_failures = 10)
        : name_(std::move(name)), max_logged_failures_(max_logged_failures) {}
    virtual ~VerificationCheck() = default;

    // Lifecycle hooks — override only what a specific check needs
    virtual void on_cycle(uint64_t /*cycle*/, const Vtop& /*dut*/, bool /*display_en*/) {}
    virtual void on_dotclk_posedge(uint64_t /*cycle*/, const Vtop& /*dut*/) {}
    virtual void on_frame_complete(int /*frame_idx*/,
                                   uint64_t /*cycle*/,
                                   const std::vector<uint16_t>& /*frame*/) {}
    virtual void on_sim_end(int /*frames_completed*/, uint64_t /*total_cycles*/) {}

    const std::string&          name()          const { return name_; }
    size_t                      failure_count() const { return total_failures_; }
    bool                        passed()        const { return total_failures_ == 0; }
    const std::vector<Failure>& failures()      const { return failures_; }

    void set_fail_fast(bool enabled) { fail_fast_ = enabled; }

protected:
    void fail(uint64_t cycle, const std::string& msg) {
        ++total_failures_;
        if (failures_.size() < max_logged_failures_) {
            failures_.push_back({name_, cycle, msg});
            std::cerr << "[ASSERT FAIL] [" << name_ << "] cycle=" << cycle
                      << ": " << msg << "\n";
        } else if (total_failures_ == max_logged_failures_ + 1) {
            std::cerr << "[ASSERT FAIL] [" << name_
                      << "] (suppressing further failure messages...)\n";
        }
        if (fail_fast_) {
            std::cerr << "[TB] Aborting immediately (fail_fast = true).\n";
            std::exit(EXIT_FAILURE);
        }
    }

    bool expect(bool cond, uint64_t cycle, const std::string& msg) {
        if (!cond) fail(cycle, msg);
        return cond;
    }

private:
    std::string          name_;
    size_t               max_logged_failures_;
    size_t               total_failures_ = 0;
    bool                 fail_fast_      = false;
    std::vector<Failure> failures_;
};

// Orchestrates all registered checks and prints a PASS/FAIL summary
class VerificationSuite {
public:
    explicit VerificationSuite(bool fail_fast = false) : fail_fast_(fail_fast) {}

    template <typename T, typename... Args>
    T& add(Args&&... args) {
        auto ptr = std::make_unique<T>(std::forward<Args>(args)...);
        ptr->set_fail_fast(fail_fast_);
        T& ref = *ptr;
        checks_.push_back(std::move(ptr));
        return ref;
    }

    void on_cycle(uint64_t cycle, const Vtop& dut, bool display_en) {
        for (auto& c : checks_) c->on_cycle(cycle, dut, display_en);
    }

    void on_dotclk_posedge(uint64_t cycle, const Vtop& dut) {
        for (auto& c : checks_) c->on_dotclk_posedge(cycle, dut);
    }

    void on_frame_complete(int frame_idx, uint64_t cycle, const std::vector<uint16_t>& frame) {
        for (auto& c : checks_) c->on_frame_complete(frame_idx, cycle, frame);
    }

    void on_sim_end(int frames_completed, uint64_t total_cycles) {
        for (auto& c : checks_) c->on_sim_end(frames_completed, total_cycles);
    }

    bool all_passed() const {
        for (const auto& c : checks_) {
            if (!c->passed()) return false;
        }
        return true;
    }

    int report_and_exit_code() const {
        std::cout << "\n================ VERIFICATION SUMMARY ================\n";
        int passed_cnt = 0;
        for (const auto& c : checks_) {
            const bool ok = c->passed();
            if (ok) ++passed_cnt;
            std::cout << (ok ? "  [PASS] " : "  [FAIL] ")
                      << std::left << std::setw(32) << c->name();
            if (!ok) {
                std::cout << " (" << c->failure_count() << " failure(s))";
            }
            std::cout << "\n";
        }
        std::cout << "------------------------------------------------------\n"
                  << "Result: " << passed_cnt << "/" << checks_.size()
                  << " checks passed.\n"
                  << "======================================================\n";
        return all_passed() ? EXIT_SUCCESS : EXIT_FAILURE;
    }

private:
    bool fail_fast_;
    std::vector<std::unique_ptr<VerificationCheck>> checks_;
};

// ============================================================================
// 1. Idle / Pre-Enable Gating Check
//    Verifies display_dotclk stays static and display_de stays 0 while
//    display_configured == 0.
// ============================================================================
class IdleDisableCheck final : public VerificationCheck {
public:
    IdleDisableCheck() : VerificationCheck("IdleDisableCheck") {}

    void on_cycle(uint64_t cycle, const Vtop& dut, bool display_en) override {
        if (display_en) return;

        if (initialized_) {
            expect(dut.display_dotclk == prev_dotclk_, cycle,
                   "display_dotclk toggled while display_configured == 0");
        }
        expect(dut.display_de == 0, cycle,
               "display_de asserted while display_configured == 0");

        prev_dotclk_ = dut.display_dotclk;
        initialized_ = true;
    }

private:
    bool initialized_ = false;
    bool prev_dotclk_ = false;
};

// ============================================================================
// 2. DOTCLK Divider & Setup/Hold Stability Check
//    Verifies:
//      - Exact 16-cycle period (8 cycles high, 8 cycles low) once locked
//      - DE/HSYNC/VSYNC/RGB565 never transition on DOTCLK rising edge or
//        while DOTCLK is high (display_output updates at dotclk_count == 4)
// ============================================================================
class DotclkTimingCheck final : public VerificationCheck {
public:
    DotclkTimingCheck() : VerificationCheck("DotclkTimingCheck") {}

    void on_cycle(uint64_t cycle, const Vtop& dut, bool display_en) override {
        if (!display_en) {
            reset_state();
            return;
        }

        const bool dotclk = dut.display_dotclk != 0;
        const bool rising = dotclk && !prev_dotclk_;
        const bool falling = !dotclk && prev_dotclk_;

        if (rising) {
            if (seen_first_fall_) {
                constexpr int expected_half = DisplaySpec::CLK_DIV / 2;
                if (low_cycles_ != expected_half) {
                    std::ostringstream oss;
                    oss << "DOTCLK low phase was " << low_cycles_
                        << " cycles, expected " << expected_half;
                    fail(cycle, oss.str());
                }
                const uint64_t period = cycle - last_posedge_cycle_;
                if (period != DisplaySpec::CLK_DIV) {
                    std::ostringstream oss;
                    oss << "DOTCLK period was " << period
                        << " cycles, expected " << DisplaySpec::CLK_DIV;
                    fail(cycle, oss.str());
                }
            }
            seen_first_rise_    = true;
            last_posedge_cycle_ = cycle;
            high_cycles_        = 1;
            low_cycles_         = 0;
        } else if (falling) {
            if (seen_first_rise_) {
                constexpr int expected_half = DisplaySpec::CLK_DIV / 2;
                if (high_cycles_ != expected_half) {
                    std::ostringstream oss;
                    oss << "DOTCLK high phase was " << high_cycles_
                        << " cycles, expected " << expected_half;
                    fail(cycle, oss.str());
                }
                seen_first_fall_ = true;
            }
            low_cycles_  = 1;
            high_cycles_ = 0;
        } else if (seen_first_rise_) {
            if (dotclk) ++high_cycles_;
            else        ++low_cycles_;
        }

        // Signal stability: outputs must be quiet on DOTCLK posedge and high phase
        if (has_prev_ && dotclk) {
            const bool changed =
                (dut.display_de     != prev_de_)    ||
                (dut.display_hsync  != prev_hsync_) ||
                (dut.display_vsync  != prev_vsync_) ||
                (dut.display_rgb565 != prev_rgb_);
            if (changed) {
                fail(cycle, "Display outputs transitioned while display_dotclk == 1 "
                            "(setup/hold violation)");
            }
        }

        prev_dotclk_ = dotclk;
        prev_de_     = dut.display_de;
        prev_hsync_  = dut.display_hsync;
        prev_vsync_  = dut.display_vsync;
        prev_rgb_    = dut.display_rgb565;
        has_prev_    = true;
    }

private:
    void reset_state() {
        seen_first_rise_ = false;
        seen_first_fall_ = false;
        has_prev_        = false;
        high_cycles_     = 0;
        low_cycles_      = 0;
    }

    bool     seen_first_rise_    = false;
    bool     seen_first_fall_    = false;
    bool     has_prev_           = false;
    bool     prev_dotclk_        = false;
    uint8_t  prev_de_            = 0;
    uint8_t  prev_hsync_         = 0;
    uint8_t  prev_vsync_         = 0;
    uint16_t prev_rgb_           = 0;
    int      high_cycles_        = 0;
    int      low_cycles_         = 0;
    uint64_t last_posedge_cycle_ = 0;
};

// ============================================================================
// 3. Display Timing & Blanking Protocol Check
//    Locks onto the first VSYNC falling edge and verifies HSYNC, VSYNC, DE,
//    and porch black-level at every (h, v) DOTCLK coordinate.
// ============================================================================
class SyncAndBlankingCheck final : public VerificationCheck {
public:
    SyncAndBlankingCheck() : VerificationCheck("SyncAndBlankingCheck") {}

    void on_dotclk_posedge(uint64_t cycle, const Vtop& dut) override {
        const bool vsync = dut.display_vsync != 0;
        const bool hsync = dut.display_hsync != 0;
        const bool de    = dut.display_de    != 0;

        // Global blanking invariants (hold even before frame lock)
        if (!de && dut.display_rgb565 != 0) {
            std::ostringstream oss;
            oss << "Non-black RGB565 (0x" << std::hex << std::setw(4) << std::setfill('0')
                << dut.display_rgb565 << ") during blanking (DE=0)";
            fail(cycle, oss.str());
        }
        if (de && (!hsync || !vsync)) {
            fail(cycle, "DE asserted during active-low HSYNC or VSYNC pulse");
        }

        // Sync coordinate tracker on first VSYNC falling edge
        if (!locked_) {
            if (prev_vsync_ && !vsync) {
                locked_ = true;
                h_      = 0;
                v_      = 0;
            }
            prev_vsync_ = vsync;
            if (!locked_) return;
        }

        const bool exp_hsync = !(h_ < DisplaySpec::HSYNC);
        const bool exp_vsync = !(v_ < DisplaySpec::VSYNC);
        const bool exp_de =
            (h_ >= DisplaySpec::HSYNC + DisplaySpec::HBP) &&
            (h_ <  DisplaySpec::HSYNC + DisplaySpec::HBP + DisplaySpec::HDAT) &&
            (v_ >= DisplaySpec::VSYNC + DisplaySpec::VBP) &&
            (v_ <  DisplaySpec::VSYNC + DisplaySpec::VBP + DisplaySpec::VDAT);

        if (hsync != exp_hsync || vsync != exp_vsync || de != exp_de) {
            std::ostringstream oss;
            oss << "Sync/DE mismatch at (h=" << h_ << ", v=" << v_ << "): "
                << "got {hsync=" << hsync << ", vsync=" << vsync << ", de=" << de << "} "
                << "expected {hsync=" << exp_hsync << ", vsync=" << exp_vsync
                << ", de=" << exp_de << "}";
            fail(cycle, oss.str());
        }

        // Advance expected raster position
        if (++h_ == DisplaySpec::HTOTAL) {
            h_ = 0;
            if (++v_ == DisplaySpec::VTOTAL) {
                v_ = 0;
            }
        }
        prev_vsync_ = vsync;
    }

private:
    bool locked_     = false;
    bool prev_vsync_ = true;
    int  h_          = 0;
    int  v_          = 0;
};

// ============================================================================
// 4. Frame Geometry, Non-Blank Sanity & Multi-Frame Determinism Check
//    Set expect_static_frames = false once you add SPI-driven animation.
// ============================================================================
class FrameIntegrityCheck final : public VerificationCheck {
public:
    explicit FrameIntegrityCheck(int target_frames, bool expect_static_frames = true)
        : VerificationCheck("FrameIntegrityCheck"),
          target_frames_(target_frames),
          expect_static_frames_(expect_static_frames) {}

    void on_frame_complete(int frame_idx,
                           uint64_t cycle,
                           const std::vector<uint16_t>& frame) override {
        if (frame.size() != DisplaySpec::FRAME_PIXELS) {
            std::ostringstream oss;
            oss << "Frame " << frame_idx << " captured " << frame.size()
                << " pixels, expected " << DisplaySpec::FRAME_PIXELS;
            fail(cycle, oss.str());
            return;
        }

        // Sanity check: frame should not be all-black or stuck at one constant color
        const uint16_t first_px = frame[0];
        bool all_same = true;
        for (uint16_t px : frame) {
            if (px != first_px) {
                all_same = false;
                break;
            }
        }
        if (all_same) {
            std::ostringstream oss;
            oss << "Frame " << frame_idx << " is solid/stuck at 0x"
                << std::hex << std::setw(4) << std::setfill('0') << first_px;
            fail(cycle, oss.str());
        }

        // Determinism across frames when SPI is idle (catches state leakage / line-buf bleed)
        if (expect_static_frames_) {
            if (frame_idx == 0) {
                frame0_ = frame;
            } else if (frame != frame0_) {
                size_t diff_cnt = 0;
                size_t first_diff = 0;
                for (size_t i = 0; i < frame.size(); ++i) {
                    if (frame[i] != frame0_[i]) {
                        if (diff_cnt == 0) first_diff = i;
                        ++diff_cnt;
                    }
                }
                const int x = static_cast<int>(first_diff % DisplaySpec::HDAT);
                const int y = static_cast<int>(first_diff / DisplaySpec::HDAT);
                std::ostringstream oss;
                oss << "Frame " << frame_idx << " differs from Frame 0 in " << diff_cnt
                    << " pixel(s); first diff at (" << x << "," << y << ") "
                    << "f0=0x" << std::hex << frame0_[first_diff]
                    << " f" << std::dec << frame_idx << "=0x" << std::hex << frame[first_diff];
                fail(cycle, oss.str());
            }
        }
    }

    void on_sim_end(int frames_completed, uint64_t total_cycles) override {
        if (frames_completed < target_frames_) {
            std::ostringstream oss;
            oss << "Simulation ended with only " << frames_completed
                << "/" << target_frames_ << " frames completed (likely timeout/stall)";
            fail(total_cycles, oss.str());
        }
    }

private:
    int                   target_frames_;
    bool                  expect_static_frames_;
    std::vector<uint16_t> frame0_;
};

// ============================================================================
// 5. Golden Reference PPM Regression Check
//    Loads a known-good P6 PPM (like your attached reference frame), converts
//    it losslessly back to RGB565, and asserts pixel-exact match.
// ============================================================================
class GoldenPpmCheck final : public VerificationCheck {
public:
    explicit GoldenPpmCheck(const std::string& ppm_path, int max_diff_samples = 5)
        : VerificationCheck("GoldenPpmCheck"),
          ppm_path_(ppm_path),
          max_diff_samples_(max_diff_samples) {
        loaded_ = load_ppm_as_rgb565(ppm_path_, golden_);
    }

    void on_frame_complete(int frame_idx,
                           uint64_t cycle,
                           const std::vector<uint16_t>& frame) override {
        if (!loaded_) {
            fail(cycle, "Could not load golden reference PPM: " + ppm_path_);
            return;
        }
        if (frame.size() != golden_.size()) {
            fail(cycle, "Frame size mismatch vs golden PPM");
            return;
        }

        size_t mismatches = 0;
        int min_x = DisplaySpec::HDAT, max_x = -1;
        int min_y = DisplaySpec::VDAT, max_y = -1;
        std::ostringstream samples;

        for (size_t i = 0; i < frame.size(); ++i) {
            if (frame[i] != golden_[i]) {
                const int x = static_cast<int>(i % DisplaySpec::HDAT);
                const int y = static_cast<int>(i / DisplaySpec::HDAT);
                min_x = std::min(min_x, x);
                max_x = std::max(max_x, x);
                min_y = std::min(min_y, y);
                max_y = std::max(max_y, y);

                if (static_cast<int>(mismatches) < max_diff_samples_) {
                    samples << " (" << x << "," << y << ": got=0x"
                            << std::hex << std::setw(4) << std::setfill('0') << frame[i]
                            << " exp=0x" << std::setw(4) << golden_[i] << std::dec << ")";
                }
                ++mismatches;
            }
        }

        if (mismatches > 0) {
            std::ostringstream oss;
            oss << "Frame " << frame_idx << " has " << mismatches
                << " pixel mismatch(es) vs " << ppm_path_
                << " in bbox [" << min_x << ".." << max_x << ", "
                << min_y << ".." << max_y << "]; samples:" << samples.str();
            fail(cycle, oss.str());
        }
    }

private:
    static bool load_ppm_as_rgb565(const std::string& path, std::vector<uint16_t>& out) {
        std::ifstream in(path, std::ios::binary);
        if (!in) return false;

        std::string magic;
        int w = 0, h = 0, maxval = 0;
        in >> magic;
        if (magic != "P6") return false;

        auto skip_ws_and_comments = [&]() {
            in >> std::ws;
            while (in.peek() == '#') {
                in.ignore(std::numeric_limits<std::streamsize>::max(), '\n');
                in >> std::ws;
            }
        };

        skip_ws_and_comments(); in >> w;
        skip_ws_and_comments(); in >> h;
        skip_ws_and_comments(); in >> maxval;
        in.get(); // Consume single whitespace byte after maxval

        if (w != DisplaySpec::HDAT || h != DisplaySpec::VDAT || maxval != 255) {
            return false;
        }

        std::vector<uint8_t> raw(DisplaySpec::FRAME_PIXELS * 3);
        in.read(reinterpret_cast<char*>(raw.data()), static_cast<std::streamsize>(raw.size()));
        if (!in) return false;

        out.resize(DisplaySpec::FRAME_PIXELS);
        for (size_t i = 0; i < DisplaySpec::FRAME_PIXELS; ++i) {
            const uint16_t r5 = (raw[3 * i + 0] >> 3) & 0x1F;
            const uint16_t g6 = (raw[3 * i + 1] >> 2) & 0x3F;
            const uint16_t b5 = (raw[3 * i + 2] >> 3) & 0x1F;
            out[i] = static_cast<uint16_t>((r5 << 11) | (g6 << 5) | b5);
        }
        return true;
    }

    std::string           ppm_path_;
    int                   max_diff_samples_;
    bool                  loaded_ = false;
    std::vector<uint16_t> golden_;
};

// ============================================================================
// 6. Background 2x2 Scaling & Parity Check (Feature-Level Example)
//    Verifies a pure-background band (e.g., rows 0..7) respects your hardware's
//    2x horizontal / 2x vertical background scaling without requiring a full
//    static golden frame. Useful once sprites start moving via SPI.
// ============================================================================
class BackgroundScalingCheck final : public VerificationCheck {
public:
    BackgroundScalingCheck(int y_start, int y_end_exclusive)
        : VerificationCheck("BackgroundScalingCheck"),
          y_start_(y_start),
          y_end_(y_end_exclusive) {}

    void on_frame_complete(int frame_idx,
                           uint64_t cycle,
                           const std::vector<uint16_t>& frame) override {
        if (frame.size() != DisplaySpec::FRAME_PIXELS) return;

        // Every pair of horizontal pixels (2x, 2x+1) and vertical lines (2y, 2y+1)
        // in a sprite-free background band must match due to {next_y[8:1], bg_px[7:2]}
        for (int y = y_start_; y + 1 < y_end_; y += 2) {
            for (int x = 0; x + 1 < DisplaySpec::HDAT; x += 2) {
                const uint16_t p00 = frame[y * DisplaySpec::HDAT + x];
                const uint16_t p10 = frame[y * DisplaySpec::HDAT + (x + 1)];
                const uint16_t p01 = frame[(y + 1) * DisplaySpec::HDAT + x];
                const uint16_t p11 = frame[(y + 1) * DisplaySpec::HDAT + (x + 1)];

                if (p00 != p10 || p00 != p01 || p00 != p11) {
                    std::ostringstream oss;
                    oss << "Frame " << frame_idx << " background 2x2 block mismatch at ("
                        << x << "," << y << ")";
                    fail(cycle, oss.str());
                    return;
                }
            }
        }
    }

private:
    int y_start_;
    int y_end_;
};

} // namespace tb_assert
