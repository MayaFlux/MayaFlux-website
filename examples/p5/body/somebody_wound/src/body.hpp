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

/** @brief A shader, with the way the thread goes put into it. */
inline std::string drawn_in(const std::string& file, const Kinesis::FieldSource& middle)
{
    auto text = text_of(file);
    text.replace(text.find("//CELL"), 6, text_of("cell.glsl"));
    text.replace(text.find("//FIELDS"), 8, as_shader(middle));
    text.replace(text.find("//THREAD"), 8, text_of("thread.glsl"));
    return text;
}

/** @brief Writes a shader beside the others, and says what it is called. */
inline std::string written(const std::string& file, const std::string& text)
{
    std::ofstream(Config::project_root() + "/data/shaders/" + file) << text;
    return file;
}
