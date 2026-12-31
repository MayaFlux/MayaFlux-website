#pragma once

#include "MayaFlux/MayaFlux.hpp"

/** @brief Threads and knots, drawn as one soft edged mesh that is made again for every frame. */
struct Threads {
    std::shared_ptr<Nodes::GpuSync::MeshWriterNode> mesh = vega.MeshWriterNode(65536) | Graphics;
    std::vector<Nodes::MeshVertex> corners;
    std::vector<uint32_t> faces;
    float wide; ///< The window's width over its height, so that a thread is as wide everywhere

    explicit Threads(std::shared_ptr<Core::Window> window)
        : wide(aspect_ratio(window))
    {
        auto drawn = vega.GeometryBuffer(mesh) | Graphics;
        drawn->setup_rendering({ .target_window = window,
            .fragment_shader = "thread.frag.spv",
            .topology = Portal::Graphics::PrimitiveTopology::TRIANGLE_LIST });

        // Where threads cross, their light adds up.
        auto light = Portal::Graphics::BlendAttachmentConfig::alpha_blend();
        light.src_color_factor = Portal::Graphics::BlendFactor::ONE;
        light.dst_color_factor = Portal::Graphics::BlendFactor::ONE;
        drawn->get_render_processor()->set_blend_attachment(light);
    }

    void corner(glm::vec2 place, glm::vec3 color, glm::vec2 from_middle)
    {
        corners.push_back({ .position = { place.x / wide, place.y, 0.0F },
            .color = { color, 1.0F }, .uv = from_middle });
    }

    /** @brief A tone. */
    void knot(glm::vec2 place, glm::vec3 color, float size)
    {
        place.x *= wide;
        const uint32_t first = corners.size();
        for (const glm::vec2 to : { glm::vec2(-1, -1), { 1, -1 }, { -1, 1 }, { 1, 1 } }) {
            corner(place + size * to, color, to);
        }
        for (const uint32_t i : { 0, 1, 2, 2, 1, 3 }) {
            faces.push_back(first + i);
        }
    }

    /**
     * @brief One unbroken ribbon from a to b, hanging to one side.
     * @param run How far along it a light has come. Past the end there is none.
     */
    void thread(glm::vec2 a, glm::vec2 b, float hang, glm::vec3 color, float thick,
        float run = 2.0F)
    {
        a.x *= wide;
        b.x *= wide;
        const int parts = 48;
        const glm::vec2 way = b - a;
        const glm::vec2 side = hang * glm::vec2(way.y, -way.x);
        const uint32_t first = corners.size();
        for (int i = 0; i <= parts; ++i) {
            const float t = 1.0F * i / parts;
            const glm::vec2 place = a + t * way + 4.0F * t * (1.0F - t) * side;
            const glm::vec2 along = glm::normalize(way + 4.0F * (1.0F - 2.0F * t) * side + 1e-6F);
            const glm::vec2 across = thick * (0.55F + 0.45F * std::sin(glm::pi<float>() * t))
                * glm::vec2(-along.y, along.x);
            const glm::vec3 lit = color * (1.0F + 2.0F * std::exp(-90.0F * (t - run) * (t - run)));
            corner(place + across, lit, { 0.0F, 1.0F });
            corner(place - across, lit, { 0.0F, -1.0F });
            if (i > 0) {
                const uint32_t at = first + 2 * i;
                faces.insert(faces.end(), { at - 2, at - 1, at, at, at - 1, at + 1 });
            }
        }
    }

    /** @brief One ribbon through many places. */
    void line(const std::vector<glm::vec2>& places, glm::vec3 color, float thick, float run = 2.0F)
    {
        const uint32_t first = corners.size();
        const size_t last = places.size() - 1;
        for (size_t i = 0; i <= last; ++i) {
            const glm::vec2 way = places[std::min(i + 1, last)] - places[i > 0 ? i - 1 : 0];
            const glm::vec2 along = glm::normalize(glm::vec2(way.x * wide, way.y) + 1e-6F);
            const glm::vec2 across = thick * glm::vec2(-along.y, along.x);
            const glm::vec2 place(places[i].x * wide, places[i].y);
            const float t = 1.0F * i / last;
            const glm::vec3 lit = color * (1.0F + 2.0F * std::exp(-120.0F * (t - run) * (t - run)));
            corner(place + across, lit, { 0.0F, 1.0F });
            corner(place - across, lit, { 0.0F, -1.0F });
            if (i > 0) {
                const uint32_t at = first + 2 * i;
                faces.insert(faces.end(), { at - 2, at - 1, at, at, at - 1, at + 1 });
            }
        }
    }

    void show()
    {
        mesh->set_mesh(corners, faces);
        corners.clear();
        faces.clear();
    }
};
