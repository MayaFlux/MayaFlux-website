#pragma once

/** Puts your lines into the shader that draws it. */

#include <fstream>

inline std::string text_of(const std::string& file)
{
    std::ifstream in(Config::project_root() + "/data/shaders/" + file);
    return { std::istreambuf_iterator<char>(in), {} };
}

/** @brief A field as the shader reads it. */
inline std::string as_shader(const Kinesis::FieldSource& field)
{
    return field.return_type + " " + field.name + "(" + field.params + ")\n{" + field.body + "}\n";
}

/** @brief The drawing, with the space it is in and the time it keeps. */
inline std::string drawn_in(const Kinesis::FieldSource& space, const Kinesis::FieldSource& when)
{
    auto text = text_of("emit.glsl");
    text.replace(text.find("//CELL"), 6, text_of("cell.glsl") + text_of("things.glsl"));
    text.replace(text.find("//FIELDS"), 8, as_shader(space) + as_shader(when));
    return text;
}
