#include "MayaFlux/MayaFlux.hpp"
#include "MayaFlux/SimulationIncludes.hpp"

void settings()
{
}

/** @brief The numbers worth changing first. */
constexpr struct {
    int wide = 72; ///< Places across
    int tall = 40; ///< Places down
    glm::vec2 span { 3.5F, 1.96F }; ///< How large it hangs in the room
    float tension = 0.06F; ///< How tight it hangs, so how high it sounds
    float pull = 1.4F; ///< How far your hand can draw it out
    float stiffen = 1500.0F; ///< How much stretching tightens it
    float wind = 0.008F; ///< How hard the gusts feed it
    float bears = 0.03F; ///< The stretch at which a thread lets go
    float seam = 1.6F; ///< How much stronger a sewn place is than a whole one
    int pegs = 8; ///< Each tunes the rows beside it
} cloth;

/** @brief What your hand is doing. The window writes it and the sheet reads it. */
struct Hand {
    std::atomic<float> x { 0.0F }, y { 0.0F };
    std::atomic<bool> holds { false };
    std::atomic<float> tunes { 0.0F }; ///< Turns of the wheel over a strip
    std::atomic<bool> sews { false };
    std::array<std::atomic<float>, cloth.pegs> pegs {}; ///< Turns of every peg, up or down
    std::atomic<float> weather { 1.0F };
};

/** @brief A sheet held at its edges. How it moves is the picture and the sound. */
struct Sheet {
    static constexpr int stride = cloth.wide + 2;
    static constexpr int size = stride * (cloth.tall + 2);
    using Field = std::vector<float>;

    Field height = Field(size), speed = Field(size), force = Field(size), held = Field(size);
    Field gusts = Field(size), lean = Field(size), veer = Field(size);
    Field threads = Field(size, 1.0F); ///< From every place to the one below it
    Field sewn = Field(size);
    Field tight = Field(cloth.tall, 1.0F); ///< Every row, against how tight it hung at first
    Field pull = Field(cloth.tall, cloth.tension), tie = pull;
    float reach = 0.0F;
    float seconds = 0.0F, rough = 0.0F;
    uint32_t seed = 7;
    std::array<std::vector<double>, 2> heard;
    std::array<double, 2> still {};
    std::array<std::vector<glm::vec4>, 2> frames;
    std::atomic<int> shown { 0 };

    static int at(int x, int y) { return (y + 1) * stride + x + 1; }

    /** @brief What pulls on one row. Everything it reads is one long list, so it runs fast. */
    void load_row(float* __restrict f, const float* __restrict h,
        const float* __restrict v, const float* __restrict hand,
        float* __restrict lean, const float* __restrict veer,
        const float* __restrict gust, const float* __restrict t, float side,
        float above, float below) const
    {
        constexpr float soft = 0.012F, drag = 0.00012F, home = 3e-5F;
        const float whisper = 3e-4F * rough;
        for (int x = 0; x < cloth.wide; ++x) {
            const float down = below * (h[x + stride] - h[x]) + soft * (v[x + stride] - v[x]);
            const float up = above * (h[x - stride] - h[x]) + soft * (v[x - stride] - v[x]);
            f[x] = side * (h[x - 1] + h[x + 1] - 2.0F * h[x])
                + soft * (v[x - 1] + v[x + 1] - 2.0F * v[x])
                + t[x] * down + t[x - stride] * up
                + hand[x] * (reach - h[x]) - home * h[x];

            // Wind feeds the movement it finds, until that is fast enough to spill it.
            const float quick = 7000.0F * v[x], fast = quick * quick;
            lean[x] += veer[x];
            f[x] += lean[x] + gust[x] * (v[x] / (1.0F + fast) + whisper);
            f[x] -= drag * v[x] * (1.0F + 0.2F * fast / (1.0F + 3e-4F * fast));
        }
    }

    static void move_row(float* __restrict h, float* __restrict v, const float* __restrict f)
    {
        for (int x = 0; x < cloth.wide; ++x) {
            v[x] += f[x];
            h[x] += v[x];
        }
    }

    /** @brief One sample of time. */
    void step()
    {
        for (int y = 0; y < cloth.tall; ++y) {
            const int i = at(0, y);
            load_row(&force[i], &height[i], &speed[i], &held[i], &lean[i],
                &veer[i], &gusts[i], &threads[i], pull[y],
                tie[std::max(y - 1, 0)], tie[y]);
        }
        for (int y = 0; y < cloth.tall; ++y) {
            const int i = at(0, y);
            move_row(&height[i], &speed[i], &force[i]);
        }
    }

    /** @brief Your hand holds a few places, and lets go of them all at once. */
    void feel(const Hand& hand)
    {
        const float x = hand.x, y = hand.y, firm = hand.holds ? 0.004F : 0.0F;
        for (int row = 0; row < cloth.tall; ++row) {
            for (int column = 0; column < cloth.wide; ++column) {
                const glm::vec2 away { column - x, row - y };
                held[at(column, row)] = firm * std::exp(-0.03F * glm::dot(away, away));
            }
        }
    }

    /** @brief Three gusts cross it at their own pace, and a slow swell leans on all of it. */
    void blow(float weather, size_t samples)
    {
        seconds += samples / 48000.0F;
        const float t = seconds, rise = weather * std::min(1.0F, 0.4F * t);
        for (int row = 0; row < cloth.tall; ++row) {
            for (int column = 0; column < cloth.wide; ++column) {
                const float x = 1.0F * column / cloth.wide, y = 1.0F * row / cloth.tall;
                float gust = 0.0F;
                for (int g = 0; g < 3; ++g) {
                    const float gx = std::fmod(0.31F * g + (0.17F + 0.06F * g) * t, 1.5F) - 0.25F;
                    const float gy = 0.5F + 0.4F * std::sin(0.41F * (g + 1) * t + 2.1F * g);
                    gust += std::exp(-30.0F * (x - gx) * (x - gx) - 22.0F * (y - gy) * (y - gy));
                }
                const float bent = 2.0F * std::sin(3.0F * y + 0.5F * t);
                const float along = std::sin(7.0F * x - 2.2F * t + bent);
                const float swell = along * std::sin(4.0F * y + 0.7F * t);
                const int i = at(column, row);
                gusts[i] = rise * cloth.wind * gust;
                veer[i] = (3e-4F * rise * swell - lean[i]) / samples;
            }
        }
    }

    /** @brief A thread stretched too far lets go. The hems at the top and the bottom never do. */
    void tear()
    {
        for (int y = 3; y < cloth.tall - 4; ++y) {
            for (int x = 0; x < cloth.wide; ++x) {
                const int i = at(x, y);
                const float stretch = threads[i] * std::abs(height[i + stride] - height[i]);
                if (sewn[i] > 0.0F) {
                    threads[i] = std::min(threads[i] + 0.002F, cloth.seam);
                } else if (threads[i] > 0.0F && stretch > cloth.bears) {
                    threads[i] = 0.0F;
                    tight[y] *= 0.985F; // a torn edge hangs a little looser
                }
            }
        }
    }

    /** @brief How much of a row is still joined to the next one. */
    float joined(int y) const
    {
        float sum = 0.0F;
        for (int x = 0; x < cloth.wide; ++x) {
            sum += std::min(threads[at(x, y)], 1.0F);
        }
        return sum / cloth.wide;
    }

    /** @brief Every row tightens by its own stretch, and rows still joined share it. */
    void tighten(const Hand& hand)
    {
        Field aim(cloth.tall);
        for (int y = 0; y < cloth.tall; ++y) {
            float sum = 0.0F;
            for (int x = -1; x < cloth.wide; ++x) {
                const float stretch = height[at(x, y) + 1] - height[at(x, y)];
                sum += stretch * stretch;
            }
            const float rest = cloth.tension * tight[y]
                * std::exp2(hand.pegs[y * cloth.pegs / cloth.tall]);
            aim[y] = rest * (1.0F + cloth.stiffen * sum / cloth.wide);
        }
        for (int round = 0; round < 12; ++round) {
            for (int y = 0; y + 1 < cloth.tall; ++y) {
                const float share = 0.4F * joined(y) * (aim[y + 1] - aim[y]);
                aim[y] += share;
                aim[y + 1] -= share;
            }
        }
        for (int y = 0; y < cloth.tall; ++y) {
            pull[y] += 0.05F * (std::clamp(aim[y], 0.008F, 0.3F) - pull[y]);
        }
        for (int y = 0; y + 1 < cloth.tall; ++y) {
            tie[y] = 0.5F * (pull[y] + pull[y + 1]);
        }
        tie.back() = pull.back();
    }

    /** @brief Tighten or slacken the whole strip your hand is over. */
    void tune(Hand& hand)
    {
        const float turns = hand.tunes.exchange(0.0F);
        if (turns == 0.0F) {
            return;
        }
        int top = std::clamp<int>(hand.y, 0, cloth.tall - 1), bottom = top;
        while (top > 0 && joined(top - 1) > 0.5F) {
            --top;
        }
        while (bottom + 1 < cloth.tall && joined(bottom) > 0.5F) {
            ++bottom;
        }
        for (int y = top; y <= bottom; ++y) {
            tight[y] = std::clamp(tight[y] * std::exp2(0.25F * turns), 0.2F, 4.0F);
        }
    }

    /** @brief The needle joins the torn threads it passes. They draw together over a second. */
    void sew(const Hand& hand)
    {
        for (int y = 3; hand.sews && y < cloth.tall - 4; ++y) {
            for (int x = 0; x < cloth.wide; ++x) {
                const glm::vec2 away { x - hand.x, y + 0.5F - hand.y };
                if (threads[at(x, y)] == 0.0F && glm::length(away) < 3.0F) {
                    sewn[at(x, y)] = 1.0F;
                }
            }
        }
    }

    /** @brief What each ear hears: how fast seven places are moving. */
    void listen()
    {
        for (int ear = 0; ear < 2; ++ear) {
            double sum = 0.0;
            for (int p = 0; p < 7; ++p) {
                const float across = 0.12F + 0.76F * glm::fract(0.618F * (p + 1) + 0.37F * ear);
                const int i = at(cloth.wide * across, cloth.tall * (p + 0.3F + 0.4F * ear) / 7);
                sum += (p % 2 ? -900.0 : 900.0) * speed[i];
            }
            still[ear] += 0.007 * (sum - still[ear]);
            heard[ear].push_back(0.6 * std::tanh(sum - still[ear]));
        }
    }

    /** @brief Hand the picture a whole frame, never a half finished one. */
    void show()
    {
        auto& frame = frames[1 - shown];
        frame.resize(size);
        for (int i = 0; i < size; ++i) {
            frame[i] = { height[i], sewn[i], threads[i], speed[i] };
        }
        shown = 1 - shown;
    }

    /** @brief Let a block of time pass. */
    void pass(Hand& hand, size_t samples)
    {
        feel(hand);
        blow(hand.weather, samples);
        tune(hand);
        sew(hand);
        heard = {};
        for (size_t n = 0; n < samples; ++n) {
            if (n % 64 == 0) {
                tear();
                tighten(hand);
            }
            seed = 1664525U * seed + 1013904223U;
            rough += 0.25F * (seed / 2147483648.0F - 1.0F - rough);
            reach += 5e-5F * ((hand.holds ? cloth.pull : 0.0F) - reach);
            step();
            listen();
        }
        show();
    }
};

/** @brief The loom it hangs in: four bars, a peg for every few rows and one below for the wind. */
struct Loom {
    std::shared_ptr<Nodes::Network::MeshNetwork> parts;
    int turning = -1; ///< The peg your hand is on
    float from = 0.0F;

    static glm::vec3 place(int peg)
    {
        if (peg == cloth.pegs) {
            return { 0.0F, -0.5F * cloth.span.y - 0.09F, 0.06F };
        }
        const float down = (peg + 0.5F) / cloth.pegs;
        return { -0.5F * cloth.span.x - 0.09F, cloth.span.y * (0.5F - down), 0.06F };
    }

    Loom(const std::shared_ptr<Core::Window>& window, const Kinesis::ViewTransform& view)
    {
        const glm::vec2 half = 0.5F * cloth.span + glm::vec2(0.09F);
        const auto bar = [](glm::vec3 a, glm::vec3 b) {
            const std::vector<glm::vec3> path { a, glm::mix(a, b, 0.5F), b };
            return Kinesis::generate_tube(path, [](float) { return 0.045F; }, 20, true);
        };

        StructureConfig::Model model;
        for (const float side : { -1.0F, 1.0F }) {
            model.components.push_back({ .mesh = bar({ side * half.x, -half.y - 0.12F, 0.0F },
                                             { side * half.x, half.y + 0.12F, 0.0F }) });
            model.components.push_back({ .mesh = bar({ -half.x - 0.12F, side * half.y, 0.0F },
                                             { half.x + 0.12F, side * half.y, 0.0F }) });
        }
        for (int peg = 0; peg <= cloth.pegs; ++peg) {
            const float large = peg == cloth.pegs ? 1.6F : 1.0F;
            model.components.push_back({
                .mesh = Kinesis::generate_box(
                    glm::vec3(0.0F), large * glm::vec3(0.075F, 0.02F, 0.03F)),
                .local_transform = glm::translate(glm::mat4(1.0F), place(peg)) });
        }

        model.render = { .target_window = window, .fragment_shader = "triangle_lit.frag.spv" };
        auto form = vega.mint(model);
        parts = form->get_network();
        form->get_render_processor()->set_view_transform(view);
        Nexus::bind_influence_block(form->get_render_processor())(Nexus::InfluenceBlock::from({
            .position = glm::vec3(-1.6F, 1.2F, 1.6F),
            .intensity = 2.4F,
            .radius = 6.0F,
            .color = glm::vec3(1.0F, 0.72F, 0.45F),
        }));
    }

    /** @brief The peg under your hand, if there is one. */
    static int near(const glm::vec2& hand)
    {
        for (int peg = 0; peg <= cloth.pegs; ++peg) {
            if (glm::distance(hand, glm::vec2(place(peg))) < 0.13F) {
                return peg;
            }
        }
        return -1;
    }

    void turn(int peg, float turns)
    {
        auto& part = parts->get_slot(4 + peg);
        part.local_transform = glm::rotate(glm::translate(glm::mat4(1.0F), place(peg)),
            1.6F * turns, glm::vec3(0.0F, 0.0F, 1.0F));
        part.dirty = true;
    }
};

/** @brief Mark every place with a tear or a seam near it, where the picture has to look closer. */
std::vector<glm::vec4> marked(std::vector<glm::vec4> frame)
{
    for (auto& place : frame) {
        place.w = 0.0F;
    }
    for (int y = 0; y < cloth.tall; ++y) {
        for (int x = 0; x < cloth.wide; ++x) {
            const auto& place = frame[Sheet::at(x, y)];
            if (place.z > 0.5F && place.y < 0.5F) {
                continue;
            }
            for (int row = std::max(y - 3, 0); row < std::min(y + 5, cloth.tall); ++row) {
                const int last = std::min(x + 6, cloth.wide);
                for (int column = std::max(x - 5, 0); column < last; ++column) {
                    frame[Sheet::at(column, row)].w = 1.0F;
                }
            }
        }
    }
    return frame;
}

void compose()
{
    auto window = create_window({ .title = "The frame", .width = 2560, .height = 1440 });
    window->show();

    const auto view = Kinesis::look_at_perspective({ 0.2F, -0.3F, 2.95F }, glm::vec3(0.0F),
        glm::radians(45.0F), aspect_ratio(window), 0.1F, 100.0F);

    auto& sheet = make_persistent<Sheet>();
    auto& hand = make_persistent<Hand>();

    // The sheet lives on the clock of the sound.
    auto left = vega.AudioBuffer() | Audio[0];
    attach_quick_process([&sheet, &hand](const std::shared_ptr<Buffers::AudioBuffer>& buffer) {
        sheet.pass(hand, buffer->get_num_samples());
        buffer->get_data() = sheet.heard[0];
    }, left);

    auto right = vega.AudioBuffer() | Audio[1];
    attach_quick_process([&sheet](const std::shared_ptr<Buffers::AudioBuffer>& buffer) {
        buffer->get_data() = sheet.heard[1];
    }, right);

    auto room = vega.mint(StructureConfig::Object {
        .mesh = Kinesis::generate_box(glm::vec3(0.0F, 0.0F, -1.6F), glm::vec3(4.0F, 2.5F, 0.01F)),
        .render = { .target_window = window, .fragment_shader = "room.frag" },
    });
    room->get_render_processor()->set_view_transform(view);

    // One thread, and where each of them lies: upright ones first, then those that cross them.
    // Everything else about them is worked out on the graphics card.
    std::vector<glm::vec3> along;
    for (int i = 0; i <= 1200; ++i) {
        along.emplace_back(i / 1200.0F, 0.0F, 0.0F);
    }

    std::vector<glm::mat4> places;
    const auto lay = [&places](int count, const auto& place) {
        for (int i = 0; i < count; ++i) {
            places.push_back(place((i + 0.5F) / count));
        }
    };
    const glm::mat4 flat(1.0F);
    const auto upright = glm::rotate(flat, glm::half_pi<float>(), glm::vec3(0.0F, 0.0F, 1.0F));
    lay(6 * (cloth.wide + 1), [&](float x) {
        return glm::translate(flat, { x, 0.0F, 0.0F }) * upright;
    });
    lay(6 * (cloth.tall + 1), [&](float y) {
        return glm::translate(flat, { 0.0F, y, 0.0F });
    });

    auto woven = vega.mint(StructureConfig::Instances {
        .prototype_mesh = Kinesis::generate_tube(along, [](float) { return 1.0F; }, 6),
        .transforms = places,
        .render = { .target_window = window,
            .vertex_shader = "cloth.vert",
            .fragment_shader = "cloth.frag" },
    });
    woven->get_network()->get_slot(0).dirty = true; // send every place once more, now that it draws

    auto drawn = woven->get_render_processor();
    drawn->set_view_transform(view);
    drawn->add_binding("weave", { 1, 0 });
    drawn->feed("weave", [&sheet] {
        return Kakshya::DataVariant(marked(sheet.frames[sheet.shown]));
    });

    const auto point = [&hand, window, view](double x, double y) {
        const auto at = normalize_coords(x, y, window);
        const auto there = Kinesis::view_plane_point(at, view).value_or(glm::vec2(9.0F));
        hand.x = cloth.wide * (there.x / cloth.span.x + 0.5F);
        hand.y = cloth.tall * (0.5F - there.y / cloth.span.y);
        return there;
    };

    auto& loom = make_persistent<Loom>(window, view);

    on_mouse_drag(window, IO::MouseButtons::Left,
        [&hand, &loom, point](double x, double y) {
            const auto there = point(x, y);
            if (loom.turning < 0) {
                return;
            }
            const bool wind = loom.turning == cloth.pegs;
            const float turns = wind ? std::clamp(loom.from + 2.0F * there.x, 0.0F, 2.0F)
                                     : std::clamp(loom.from + 2.0F * there.y, -1.5F, 1.5F);
            (wind ? hand.weather : hand.pegs[loom.turning]) = turns;
            loom.turn(loom.turning, wind ? 1.0F - turns : turns);
        },
        [&hand, &loom, point](double x, double y) {
            const auto there = point(x, y);
            loom.turning = Loom::near(there);
            hand.holds = loom.turning < 0;
            if (loom.turning == cloth.pegs) {
                loom.from = hand.weather - 2.0F * there.x;
            } else if (loom.turning >= 0) {
                loom.from = hand.pegs[loom.turning] - 2.0F * there.y;
            }
        },
        [&hand, &loom](double, double) {
            hand.holds = false;
            loom.turning = -1;
        });

    on_mouse_move(window, point);
    on_scroll(window, [&hand](double, double turns) { hand.tunes += turns; });

    on_mouse_drag(window, IO::MouseButtons::Right, point,
        [&hand, point](double x, double y) {
            point(x, y);
            hand.sews = true;
        },
        [&hand](double, double) { hand.sews = false; });
}
