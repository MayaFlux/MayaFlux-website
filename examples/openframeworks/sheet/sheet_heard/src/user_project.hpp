#include "MayaFlux/MayaFlux.hpp"

void settings()
{
}

/** @brief The numbers worth changing first. */
constexpr struct {
    int wide = 72; ///< Places across
    int tall = 40; ///< Places down
    glm::vec2 span { 3.5F, 1.96F }; ///< How large it hangs in the room
    float tension = 0.06F; ///< How tight it hangs, so how high it sounds
    float pull = 0.8F; ///< How far your hand can draw it out
    float stiffen = 1500.0F; ///< How much stretching tightens it
} cloth;

/** @brief What your hand is doing. The window writes it and the sheet reads it. */
struct Hand {
    std::atomic<float> x { 0.0F }, y { 0.0F };
    std::atomic<bool> holds { false };
};

/** @brief A sheet held at its edges. How it moves is the picture and the sound. */
struct Sheet {
    static constexpr int stride = cloth.wide + 2;
    static constexpr int size = stride * (cloth.tall + 2);
    using Field = std::vector<float>;

    Field height = Field(size), speed = Field(size), force = Field(size), held = Field(size);
    float tension = cloth.tension;
    float reach = 0.0F;
    std::array<std::vector<double>, 2> heard;
    std::array<double, 2> still {};
    std::array<std::vector<glm::vec4>, 2> frames;
    std::atomic<int> shown { 0 };

    static int at(int x, int y) { return (y + 1) * stride + x + 1; }

    /** @brief What pulls on one row. Everything it reads is one long list, so it runs fast. */
    void load_row(float* __restrict f, const float* __restrict h,
        const float* __restrict v, const float* __restrict hand, float side) const
    {
        constexpr float soft = 0.012F, drag = 0.00012F, home = 3e-5F;
        for (int x = 0; x < cloth.wide; ++x) {
            const float around = h[x - 1] + h[x + 1] + h[x - stride] + h[x + stride] - 4.0F * h[x];
            const float rub = v[x - 1] + v[x + 1] + v[x - stride] + v[x + stride] - 4.0F * v[x];
            f[x] = side * around + soft * rub + hand[x] * (reach - h[x]) - home * h[x];
            f[x] -= drag * v[x];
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
            load_row(&force[i], &height[i], &speed[i], &held[i], tension);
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

    /** @brief Stretching tightens it, which is why the pitch bends as you pull. */
    void tighten()
    {
        float sum = 0.0F;
        for (int y = 0; y < cloth.tall; ++y) {
            for (int x = -1; x < cloth.wide; ++x) {
                const float stretch = height[at(x, y) + 1] - height[at(x, y)];
                sum += stretch * stretch;
            }
        }
        const float aim = cloth.tension * (1.0F + cloth.stiffen * sum / (cloth.wide * cloth.tall));
        tension += 0.05F * (std::min(aim, 0.3F) - tension);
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
            frame[i] = { height[i], 0.0F, 1.0F, speed[i] };
        }
        shown = 1 - shown;
    }

    /** @brief Let a block of time pass. */
    void pass(const Hand& hand, size_t samples)
    {
        feel(hand);
        heard = {};
        for (size_t n = 0; n < samples; ++n) {
            if (n % 64 == 0) {
                tighten();
            }
            reach += 5e-5F * ((hand.holds ? cloth.pull : 0.0F) - reach);
            step();
            listen();
        }
        show();
    }
};

void compose()
{
    auto window = create_window({ .title = "It is heard", .width = 2560, .height = 1440 });
    window->show();

    const auto view = Kinesis::look_at_perspective({ 0.2F, -0.3F, 2.3F }, glm::vec3(0.0F),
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
        return Kakshya::DataVariant(sheet.frames[sheet.shown]);
    });

    const auto point = [&hand, window, view](double x, double y) {
        const auto at = normalize_coords(x, y, window);
        const auto there = Kinesis::view_plane_point(at, view).value_or(glm::vec2(9.0F));
        hand.x = cloth.wide * (there.x / cloth.span.x + 0.5F);
        hand.y = cloth.tall * (0.5F - there.y / cloth.span.y);
        return there;
    };

    on_mouse_drag(window, IO::MouseButtons::Left, point,
        [&hand, point](double x, double y) {
            point(x, y);
            hand.holds = true;
        },
        [&hand](double, double) { hand.holds = false; });
}
