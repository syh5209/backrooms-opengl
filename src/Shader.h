#pragma once
#include <glad/glad.h>
#include <glm/glm.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <string>
#include <vector>
#include <fstream>
#include <sstream>
#include <iostream>

// Small GLSL program wrapper. Shader sources are ALWAYS read from disk at runtime,
// never embedded as string constants (lab requirement 3.2).
class Shader {
public:
    GLuint id = 0;

    bool load(const std::string& vertPath, const std::string& fragPath) {
        std::string vsrc = readFile(vertPath);
        std::string fsrc = readFile(fragPath);
        if (vsrc.empty() || fsrc.empty()) return false;

        GLuint vs = compile(GL_VERTEX_SHADER, vsrc, vertPath);
        GLuint fs = compile(GL_FRAGMENT_SHADER, fsrc, fragPath);
        if (!vs || !fs) return false;

        id = glCreateProgram();
        glAttachShader(id, vs);
        glAttachShader(id, fs);
        glLinkProgram(id);
        int ok = 0;
        glGetProgramiv(id, GL_LINK_STATUS, &ok);
        if (!ok) {
            char log[2048];
            glGetProgramInfoLog(id, sizeof(log), nullptr, log);
            std::cerr << "[shader] link failed (" << vertPath << ", " << fragPath << "):\n" << log << "\n";
            return false;
        }
        glDeleteShader(vs);
        glDeleteShader(fs);
        return true;
    }

    void use() const { glUseProgram(id); }

    void set(const std::string& n, int v) const { glUniform1i(loc(n), v); }
    void set(const std::string& n, float v) const { glUniform1f(loc(n), v); }
    void set(const std::string& n, const glm::vec2& v) const { glUniform2fv(loc(n), 1, glm::value_ptr(v)); }
    void set(const std::string& n, const glm::vec3& v) const { glUniform3fv(loc(n), 1, glm::value_ptr(v)); }
    void set(const std::string& n, const glm::vec4& v) const { glUniform4fv(loc(n), 1, glm::value_ptr(v)); }
    void set(const std::string& n, const glm::mat4& m) const { glUniformMatrix4fv(loc(n), 1, GL_FALSE, glm::value_ptr(m)); }
    void setArray(const std::string& n, const float* v, int count) const { glUniform1fv(loc(n), count, v); }
    void setArray3(const std::string& n, const float* v, int count) const { glUniform3fv(loc(n), count, v); }

private:
    GLint loc(const std::string& n) const { return glGetUniformLocation(id, n.c_str()); }

    static std::string readFile(const std::string& path) {
        std::ifstream f(path, std::ios::binary);
        if (!f) {
            // allow launching from build/ as well as the project root
            std::ifstream f2("../" + path, std::ios::binary);
            if (!f2) {
                std::cerr << "[shader] cannot open " << path << "\n";
                return {};
            }
            std::stringstream ss; ss << f2.rdbuf(); return ss.str();
        }
        std::stringstream ss; ss << f.rdbuf(); return ss.str();
    }

    static GLuint compile(GLenum type, const std::string& src, const std::string& name) {
        GLuint s = glCreateShader(type);
        const char* p = src.c_str();
        glShaderSource(s, 1, &p, nullptr);
        glCompileShader(s);
        int ok = 0;
        glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
        if (!ok) {
            char log[2048];
            glGetShaderInfoLog(s, sizeof(log), nullptr, log);
            std::cerr << "[shader] compile failed " << name << ":\n" << log << "\n";
            glDeleteShader(s);
            return 0;
        }
        return s;
    }
};