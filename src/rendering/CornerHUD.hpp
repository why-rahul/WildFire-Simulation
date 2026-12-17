
#pragma once

#include <GL/gl.h>
#include <GL/glext.h>

#include <algorithm>
#include <array>
#include <vector>
#include <string>
#include <stdexcept>
#include <cstddef>
#include <cctype>
#include <cstdio>
#include <cmath>


class CornerHUD
{
public:

    // ==========================================
    // LIVE SIMULATION DATA
    // ==========================================

    struct Data
    {
        bool engine = false;
        bool flightMode = false;

        float rpm = 0.0f;
        float altitude = 0.0f;
        float speed = 0.0f;

        std::string view = "FREE CAMERA";

        int healthy = 0;
        int heating = 0;
        int burning = 0;
        int burnt = 0;
        int extinguished = 0;

        bool fireActive = true;
        bool fast = false;

        float water = 0.0f;
        float waterFraction = 0.0f;

        std::string bucketStatus = "STOWED";
    };


private:

    // ==========================================
    // OPENGL RESOURCES
    // ==========================================

    GLuint vao = 0;
    GLuint vbo = 0;
    GLuint program = 0;

    GLint screenLocation = -1;


    struct Color
    {
        float r, g, b, a;
    };


    struct Vertex
    {
        float x, y;
        float r, g, b, a;
    };


    std::vector<Vertex> vertices;

    using Glyph = std::array<unsigned char, 7>;


    // ==========================================
    // HUD COLOR PALETTE
    // ==========================================

    static constexpr Color BACKGROUND{
        0.035f, 0.065f, 0.095f, 0.93f
    };

    static constexpr Color BORDER{
        0.25f, 0.34f, 0.40f, 0.85f
    };

    static constexpr Color DIVIDER{
        0.25f, 0.34f, 0.40f, 0.80f
    };

    static constexpr Color WHITE{
        0.94f, 0.97f, 0.99f, 1.0f
    };

    static constexpr Color MUTED{
        0.65f, 0.74f, 0.80f, 1.0f
    };

    static constexpr Color TEAL{
        0.38f, 0.86f, 0.76f, 1.0f
    };

    static constexpr Color GREEN{
        0.48f, 0.92f, 0.65f, 1.0f
    };

    static constexpr Color BLUE{
        0.35f, 0.78f, 1.0f, 1.0f
    };

    static constexpr Color ORANGE{
        1.0f, 0.61f, 0.28f, 1.0f
    };

    static constexpr Color YELLOW{
        0.96f, 0.82f, 0.37f, 1.0f
    };

    static constexpr Color RED{
        1.0f, 0.38f, 0.32f, 1.0f
    };

    static constexpr Color TRACK{
        0.15f, 0.22f, 0.28f, 1.0f
    };


    // ==========================================
    // BUILT-IN 5 X 7 FONT
    // ==========================================

    static Glyph glyph(char c)
    {
        c = static_cast<char>(
            std::toupper(
                static_cast<unsigned char>(c)
            )
        );

        switch (c)
        {
            case 'A': return {14,17,17,31,17,17,17};
            case 'B': return {30,17,17,30,17,17,30};
            case 'C': return {14,17,16,16,16,17,14};
            case 'D': return {30,17,17,17,17,17,30};
            case 'E': return {31,16,16,30,16,16,31};
            case 'F': return {31,16,16,30,16,16,16};
            case 'G': return {14,17,16,23,17,17,15};
            case 'H': return {17,17,17,31,17,17,17};
            case 'I': return {31,4,4,4,4,4,31};
            case 'J': return {7,2,2,2,18,18,12};
            case 'K': return {17,18,20,24,20,18,17};
            case 'L': return {16,16,16,16,16,16,31};
            case 'M': return {17,27,21,21,17,17,17};
            case 'N': return {17,25,21,19,17,17,17};
            case 'O': return {14,17,17,17,17,17,14};
            case 'P': return {30,17,17,30,16,16,16};
            case 'Q': return {14,17,17,17,21,18,13};
            case 'R': return {30,17,17,30,20,18,17};
            case 'S': return {15,16,16,14,1,1,30};
            case 'T': return {31,4,4,4,4,4,4};
            case 'U': return {17,17,17,17,17,17,14};
            case 'V': return {17,17,17,17,17,10,4};
            case 'W': return {17,17,17,21,21,21,10};
            case 'X': return {17,17,10,4,10,17,17};
            case 'Y': return {17,17,10,4,4,4,4};
            case 'Z': return {31,1,2,4,8,16,31};

            case '0': return {14,17,19,21,25,17,14};
            case '1': return {4,12,4,4,4,4,14};
            case '2': return {14,17,1,2,4,8,31};
            case '3': return {30,1,1,14,1,1,30};
            case '4': return {2,6,10,18,31,2,2};
            case '5': return {31,16,16,30,1,1,30};
            case '6': return {14,16,16,30,17,17,14};
            case '7': return {31,1,2,4,8,8,8};
            case '8': return {14,17,17,14,17,17,14};
            case '9': return {14,17,17,15,1,1,14};

            case ':': return {0,4,4,0,4,4,0};
            case '.': return {0,0,0,0,0,6,6};
            case '-': return {0,0,0,31,0,0,0};
            case '/': return {1,2,2,4,8,8,16};
            case '%': return {17,2,4,8,16,17,0};
            case '+': return {0,4,4,31,4,4,0};
            case '!': return {4,4,4,4,4,0,4};
            case '?': return {14,17,1,2,4,0,4};

            default:
                return {0,0,0,0,0,0,0};
        }
    }


    // ==========================================
    // SHADER COMPILATION
    // ==========================================

    static GLuint compile(
        GLenum type,
        const char* source)
    {
        GLuint shader = glCreateShader(type);

        glShaderSource(
            shader, 1, &source, nullptr
        );

        glCompileShader(shader);

        GLint success = 0;

        glGetShaderiv(
            shader,
            GL_COMPILE_STATUS,
            &success
        );

        if (!success)
        {
            char log[2048]{};

            glGetShaderInfoLog(
                shader,
                sizeof(log),
                nullptr,
                log
            );

            glDeleteShader(shader);

            throw std::runtime_error(
                std::string("Corner HUD shader: ") + log
            );
        }

        return shader;
    }


    // ==========================================
    // RECTANGLE GEOMETRY
    // ==========================================

    void rectangle(
        float x,
        float y,
        float w,
        float h,
        Color color)
    {
        if (w <= 0.0f || h <= 0.0f)
            return;

        auto add = [&](float px, float py)
        {
            vertices.push_back({
                px, py,
                color.r,
                color.g,
                color.b,
                color.a
            });
        };

        add(x, y);
        add(x + w, y);
        add(x + w, y + h);

        add(x, y);
        add(x + w, y + h);
        add(x, y + h);
    }


    // ==========================================
    // TEXT RENDERING
    // ==========================================

    static float textWidth(
        const std::string& value,
        float scale)
    {
        if (value.empty())
            return 0.0f;

        return
            (float(value.size()) * 6.0f - 1.0f)
            * scale;
    }


    void text(
        float x,
        float y,
        const std::string& value,
        float scale,
        Color color)
    {
        for (char c : value)
        {
            Glyph bitmap = glyph(c);

            for (int row = 0; row < 7; ++row)
            {
                int col = 0;

                // Merge adjacent pixels into one
                // rectangle to reduce vertex count.

                while (col < 5)
                {
                    if (!(bitmap[row] &
                        (1 << (4 - col))))
                    {
                        ++col;
                        continue;
                    }

                    int start = col;

                    while (
                        col < 5 &&
                        (bitmap[row] &
                            (1 << (4 - col)))
                    )
                    {
                        ++col;
                    }

                    rectangle(
                        x + start * scale,
                        y + row * scale,

                        (col - start) * scale,
                        scale,

                        color
                    );
                }
            }

            x += 6.0f * scale;
        }
    }


    void rightText(
        float right,
        float y,
        const std::string& value,
        float scale,
        Color color)
    {
        text(
            right - textWidth(value, scale),
            y,
            value,
            scale,
            color
        );
    }


    void centeredText(
        float x,
        float y,
        float width,
        const std::string& value,
        float scale,
        Color color)
    {
        float left =
            x + (width -
                textWidth(value, scale)) * 0.5f;

        text(
            left,
            y,
            value,
            scale,
            color
        );
    }


    // ==========================================
    // NUMBER FORMATTING
    // ==========================================

    static std::string decimal(float value)
    {
        char buffer[32];

        std::snprintf(
            buffer,
            sizeof(buffer),
            "%.1f",
            static_cast<double>(value)
        );

        return std::string(buffer);
    }


    // ==========================================
    // PANEL BACKGROUND
    // ==========================================

    void panel(
        float x,
        float y,
        float w,
        float h,
        Color accent)
    {
        // Soft offset shadow.

        rectangle(
            x + 3.0f,
            y + 4.0f,
            w,
            h,

            {0.0f, 0.0f, 0.0f, 0.20f}
        );

        // Main panel.

        rectangle(
            x, y, w, h,
            BACKGROUND
        );

        // Thin border.

        rectangle(x, y, w, 1.0f, BORDER);
        rectangle(x, y + h - 1, w, 1.0f, BORDER);
        rectangle(x, y, 1.0f, h, BORDER);
        rectangle(x + w - 1, y, 1.0f, h, BORDER);

        // Colored upper accent.

        rectangle(
            x, y, w, 3.0f,
            accent
        );
    }


    // ==========================================
    // LABEL AND VALUE ROW
    // ==========================================

    void infoRow(
        float x,
        float y,
        float width,

        const std::string& label,
        const std::string& value,

        Color valueColor = WHITE)
    {
        text(
            x,
            y,
            label,
            1.55f,
            MUTED
        );

        rightText(
            x + width,
            y,
            value,
            1.55f,
            valueColor
        );
    }


    // ==========================================
    // QUICK CONTROL ROW
    // ==========================================

    void controlRow(
        float x,
        float y,
        float width,

        const std::string& key,
        const std::string& description)
    {
        text(
            x,
            y,
            key,
            1.45f,
            WHITE
        );

        rightText(
            x + width,
            y,
            description,
            1.45f,
            MUTED
        );
    }


    // ==========================================
    // PROGRESS BAR
    // ==========================================

    void progressBar(
        float x,
        float y,
        float w,
        float h,
        float fraction,
        Color color)
    {
        fraction = std::clamp(
            fraction,
            0.0f,
            1.0f
        );

        rectangle(
            x, y, w, h,
            TRACK
        );

        rectangle(
            x, y,
            w * fraction,
            h,
            color
        );
    }


    // ==========================================
    // UPPER LEFT: FLIGHT AND CONTROLS
    // ==========================================

    void drawFlightPanel(
        float x,
        float y,
        float width,
        const Data& d)
    {
        constexpr float height = 350.0f;

        constexpr float padding = 14.0f;

        float left = x + padding;

        float contentWidth =
            width - padding * 2.0f;

        panel(
            x, y,
            width, height,
            TEAL
        );


        // Main heading.

        text(
            left,
            y + 15.0f,
            "FLIGHT STATUS",
            2.0f,
            TEAL
        );

        rectangle(
            left,
            y + 36.0f,
            contentWidth,
            1.0f,
            DIVIDER
        );


        // Engine status.

        std::string engineStatus =
            !d.engine
                ? "OFF"
                : d.rpm < 240.0f
                    ? "STARTING"
                    : "RUNNING";

        Color engineColor =
            !d.engine
                ? MUTED
                : d.rpm < 240.0f
                    ? YELLOW
                    : GREEN;

        infoRow(
            left, y + 46,
            contentWidth,
            "ENGINE",
            engineStatus,
            engineColor
        );


        // Rotor speed.

        infoRow(
            left, y + 64,
            contentWidth,
            "RPM",
            std::to_string(int(d.rpm))
        );


        // Altitude.

        infoRow(
            left, y + 82,
            contentWidth,
            "ALTITUDE",
            decimal(d.altitude)
        );


        // Horizontal speed.

        infoRow(
            left, y + 100,
            contentWidth,
            "SPEED",
            decimal(d.speed)
        );


        // Control mode.

        infoRow(
            left, y + 118,
            contentWidth,
            "MODE",
            d.flightMode ? "FLIGHT" : "FREE",
            TEAL
        );


        // Camera perspective.

        infoRow(
            left, y + 136,
            contentWidth,
            "VIEW",
            d.view,
            TEAL
        );


        // Section separator.

        rectangle(
            left,
            y + 155,
            contentWidth,
            1.0f,
            DIVIDER
        );


        // Quick controls heading.

        text(
            left,
            y + 166,
            "QUICK CONTROLS",
            1.75f,
            TEAL
        );


        // Important keyboard controls.

        const std::array<
            std::array<const char*, 2>, 11
        > controls = {{
            {{"H / C", "MODE / VIEW"}},
            {{"I / F11", "ENGINE / HUD"}},
            {{"W A S D", "MOVE"}},
            {{"Q / E", "ROTATE"}},
            {{"SPACE / CTRL", "UP / DOWN"}},
            {{"SHIFT", "BOOST"}},
            {{"B / N / M", "BUCKET / CABLE"}},
            {{"F / G", "FILL / DROP"}},
            {{"F2-F4 / F12", "TIME OF DAY"}},
            {{"1-5 / R", "CAMERA PRESETS"}},
            {{"F5 / F9", "PAUSE / RESET"}}
        }};

        float rowY = y + 190.0f;

        for (const auto& control : controls)
        {
            controlRow(
                left,
                rowY,
                contentWidth,
                control[0],
                control[1]
            );

            rowY += 14.0f;
        }
    }


    // ==========================================
    // UPPER RIGHT: WILDFIRE AND WATER
    // ==========================================

    void drawWildfirePanel(
        float x,
        float y,
        float width,
        const Data& d)
    {
        constexpr float height = 283.0f;

        constexpr float padding = 14.0f;

        float left = x + padding;

        float contentWidth =
            width - padding * 2.0f;

        panel(
            x, y,
            width, height,
            ORANGE
        );


        // Main heading.

        text(
            left,
            y + 15,
            "WILDFIRE STATUS",
            2.0f,
            ORANGE
        );

        rectangle(
            left,
            y + 36,
            contentWidth,
            1.0f,
            DIVIDER
        );


        // Tree statistics.

        infoRow(
            left, y + 46,
            contentWidth,
            "HEALTHY",
            std::to_string(d.healthy),
            GREEN
        );

        infoRow(
            left, y + 64,
            contentWidth,
            "HEATING",
            std::to_string(d.heating),
            YELLOW
        );

        infoRow(
            left, y + 82,
            contentWidth,
            "BURNING",
            std::to_string(d.burning),
            d.burning > 0 ? ORANGE : GREEN
        );

        infoRow(
            left, y + 100,
            contentWidth,
            "BURNT",
            std::to_string(d.burnt),
            MUTED
        );

        infoRow(
            left, y + 118,
            contentWidth,
            "EXTINGUISHED",
            std::to_string(d.extinguished),
            TEAL
        );


        // Simulation status.

        std::string simulationStatus =
            !d.fireActive
                ? "PAUSED"
                : d.fast
                    ? "FAST"
                    : "SLOW";

        infoRow(
            left, y + 136,
            contentWidth,
            "SIMULATION",
            simulationStatus,

            !d.fireActive
                ? YELLOW
                : d.fast
                    ? ORANGE
                    : GREEN
        );


        // Water section separator.

        rectangle(
            left,
            y + 155,
            contentWidth,
            1.0f,
            DIVIDER
        );


        // ======================================
        // WATER CAPACITY
        // ======================================

        text(
            left,
            y + 166,
            "WATER CAPACITY",
            1.75f,
            BLUE
        );

        float fraction = std::clamp(
            d.waterFraction,
            0.0f,
            1.0f
        );

        int litres = static_cast<int>(
            std::round(
                std::clamp(
                    d.water,
                    0.0f,
                    1000.0f
                )
            )
        );

        std::string waterText =
            std::to_string(litres);

        // Large numeric reading.

        text(
            left,
            y + 190,
            waterText,
            2.5f,
            WHITE
        );

        text(
            left +
                textWidth(waterText, 2.5f) +
                9.0f,

            y + 197,

            "/ 1000 L",

            1.5f,

            MUTED
        );


        // Percentage.

        rightText(
            left + contentWidth,
            y + 197,

            std::to_string(
                int(std::round(fraction * 100.0f))
            ) + "%",

            1.6f,

            BLUE
        );


        // Water progress bar.

        progressBar(
            left,
            y + 219,
            contentWidth,
            9.0f,
            fraction,
            BLUE
        );


        // ======================================
        // BUCKET STATE AND WARNINGS
        // ======================================

        std::string status = d.bucketStatus;

        bool warning =
            status.find("OBSTACLE") !=
                std::string::npos ||

            status.find("LOWER") !=
                std::string::npos ||

            status.find("ASCEND") !=
                std::string::npos ||

            status.find("LIMIT") !=
                std::string::npos ||

            status.find("START ENGINE") !=
                std::string::npos ||

            status.find("EMPTY BUCKET") !=
                std::string::npos;

        bool active =
            status == "FILLING" ||
            status == "RELEASING WATER";

        Color statusColor =
            warning
                ? YELLOW
                : active
                    ? BLUE
                    : GREEN;

        if (status.find("OBSTACLE") !=
            std::string::npos)
        {
            statusColor = RED;
        }


        // Compact status background.

        Color statusBackground = {
            statusColor.r * 0.17f,
            statusColor.g * 0.17f,
            statusColor.b * 0.17f,
            0.95f
        };

        rectangle(
            left,
            y + 243,

            contentWidth,
            26.0f,

            statusBackground
        );

        rectangle(
            left,
            y + 243,
            2.0f,
            26.0f,
            statusColor
        );


        // Automatically fit longer messages.

        float fontScale = 1.55f;

        float requiredWidth =
            textWidth(status, fontScale);

        if (requiredWidth > contentWidth - 12.0f)
        {
            fontScale *=
                (contentWidth - 12.0f) /
                requiredWidth;
        }

        centeredText(
            left,

            y + 243.0f +
                (26.0f - fontScale * 7.0f) * 0.5f,

            contentWidth,

            status,

            fontScale,

            statusColor
        );
    }


    // ==========================================
    // INITIALIZE OPENGL
    // ==========================================

    void initialize()
    {
        const char* vertexSource = R"GLSL(

            #version 330 core

            layout(location = 0) in vec2 aPosition;

            layout(location = 1) in vec4 aColor;

            uniform vec2 uScreen;

            out vec4 VertexColor;

            void main()
            {
                vec2 p = aPosition / uScreen;

                gl_Position = vec4(
                    p.x * 2.0 - 1.0,
                    1.0 - p.y * 2.0,
                    0.0,
                    1.0
                );

                VertexColor = aColor;
            }

        )GLSL";


        const char* fragmentSource = R"GLSL(

            #version 330 core

            in vec4 VertexColor;

            out vec4 FragColor;

            void main()
            {
                FragColor = VertexColor;
            }

        )GLSL";


        GLuint vs = compile(
            GL_VERTEX_SHADER,
            vertexSource
        );

        GLuint fs = 0;

        try
        {
            fs = compile(
                GL_FRAGMENT_SHADER,
                fragmentSource
            );
        }
        catch (...)
        {
            glDeleteShader(vs);
            throw;
        }

        program = glCreateProgram();

        glAttachShader(program, vs);
        glAttachShader(program, fs);

        glLinkProgram(program);

        glDeleteShader(vs);
        glDeleteShader(fs);

        GLint success = 0;

        glGetProgramiv(
            program,
            GL_LINK_STATUS,
            &success
        );

        if (!success)
        {
            char log[2048]{};

            glGetProgramInfoLog(
                program,
                sizeof(log),
                nullptr,
                log
            );

            glDeleteProgram(program);

            program = 0;

            throw std::runtime_error(
                std::string("Corner HUD link: ") + log
            );
        }

        screenLocation = glGetUniformLocation(
            program,
            "uScreen"
        );


        // Create VAO and VBO.

        glGenVertexArrays(1, &vao);

        glGenBuffers(1, &vbo);

        glBindVertexArray(vao);

        glBindBuffer(
            GL_ARRAY_BUFFER,
            vbo
        );


        // Vertex position.

        glVertexAttribPointer(
            0,
            2,
            GL_FLOAT,
            GL_FALSE,
            sizeof(Vertex),
            nullptr
        );

        glEnableVertexAttribArray(0);


        // Vertex color.

        glVertexAttribPointer(
            1,
            4,
            GL_FLOAT,
            GL_FALSE,
            sizeof(Vertex),

            reinterpret_cast<void*>(
                offsetof(Vertex, r)
            )
        );

        glEnableVertexAttribArray(1);

        glBindVertexArray(0);

        glBindBuffer(
            GL_ARRAY_BUFFER,
            0
        );

        vertices.reserve(40000);
    }


public:

    // ==========================================
    // CONSTRUCTOR AND DESTRUCTOR
    // ==========================================

    CornerHUD()
    {
        initialize();
    }


    ~CornerHUD()
    {
        glDeleteBuffers(1, &vbo);

        glDeleteVertexArrays(1, &vao);

        glDeleteProgram(program);
    }


    CornerHUD(const CornerHUD&) = delete;

    CornerHUD& operator=(const CornerHUD&) = delete;


    // ==========================================
    // MAIN HUD RENDERING
    // ==========================================

    void draw(
        int width,
        int height,
        const Data& data)
    {
        if (width < 640 || height < 360)
            return;

        vertices.clear();


        // Responsive resolution-independent layout.

        float scale = 0.80f * std::min(
            float(width) / 1280.0f,
            float(height) / 720.0f
        );

        float screenWidth =
            float(width) / scale;

        float screenHeight =
            float(height) / scale;


        constexpr float margin = 14.0f;

        constexpr float panelWidth = 280.0f;


        // Exactly two panels.

        drawFlightPanel(
            margin,
            margin,
            panelWidth,
            data
        );

        drawWildfirePanel(
            screenWidth - panelWidth - margin,
            margin,
            panelWidth,
            data
        );


        // ======================================
        // SAVE EXISTING OPENGL STATE
        // ======================================

        GLint previousProgram = 0;
        GLint previousVAO = 0;
        GLint previousVBO = 0;

        GLint blendSrcRGB = 0;
        GLint blendDstRGB = 0;
        GLint blendSrcAlpha = 0;
        GLint blendDstAlpha = 0;

        GLint blendEquationRGB = 0;
        GLint blendEquationAlpha = 0;

        GLboolean depthWrite = GL_TRUE;

        GLboolean depthEnabled =
            glIsEnabled(GL_DEPTH_TEST);

        GLboolean blendEnabled =
            glIsEnabled(GL_BLEND);

        GLboolean cullEnabled =
            glIsEnabled(GL_CULL_FACE);

        GLboolean scissorEnabled =
            glIsEnabled(GL_SCISSOR_TEST);

        glGetIntegerv(
            GL_CURRENT_PROGRAM,
            &previousProgram
        );

        glGetIntegerv(
            GL_VERTEX_ARRAY_BINDING,
            &previousVAO
        );

        glGetIntegerv(
            GL_ARRAY_BUFFER_BINDING,
            &previousVBO
        );

        glGetBooleanv(
            GL_DEPTH_WRITEMASK,
            &depthWrite
        );

        glGetIntegerv(
            GL_BLEND_SRC_RGB,
            &blendSrcRGB
        );

        glGetIntegerv(
            GL_BLEND_DST_RGB,
            &blendDstRGB
        );

        glGetIntegerv(
            GL_BLEND_SRC_ALPHA,
            &blendSrcAlpha
        );

        glGetIntegerv(
            GL_BLEND_DST_ALPHA,
            &blendDstAlpha
        );

        glGetIntegerv(
            GL_BLEND_EQUATION_RGB,
            &blendEquationRGB
        );

        glGetIntegerv(
            GL_BLEND_EQUATION_ALPHA,
            &blendEquationAlpha
        );


        // ======================================
        // CONFIGURE HUD RENDERING
        // ======================================

        glDisable(GL_DEPTH_TEST);

        glDepthMask(GL_FALSE);

        glDisable(GL_CULL_FACE);

        glDisable(GL_SCISSOR_TEST);

        glEnable(GL_BLEND);

        glBlendEquation(GL_FUNC_ADD);

        glBlendFunc(
            GL_SRC_ALPHA,
            GL_ONE_MINUS_SRC_ALPHA
        );

        glUseProgram(program);

        glUniform2f(
            screenLocation,

            screenWidth,

            screenHeight
        );

        glBindVertexArray(vao);

        glBindBuffer(
            GL_ARRAY_BUFFER,
            vbo
        );


        // Upload both panels together.

        glBufferData(
            GL_ARRAY_BUFFER,

            static_cast<GLsizeiptr>(
                vertices.size() * sizeof(Vertex)
            ),

            vertices.data(),

            GL_STREAM_DRAW
        );


        // One draw call for the entire HUD.

        glDrawArrays(
            GL_TRIANGLES,
            0,
            static_cast<GLsizei>(
                vertices.size()
            )
        );


        // ======================================
        // RESTORE OPENGL STATE
        // ======================================

        glBindVertexArray(
            static_cast<GLuint>(previousVAO)
        );

        glBindBuffer(
            GL_ARRAY_BUFFER,
            static_cast<GLuint>(previousVBO)
        );

        glUseProgram(
            static_cast<GLuint>(previousProgram)
        );

        glDepthMask(depthWrite);

        glBlendFuncSeparate(
            blendSrcRGB,
            blendDstRGB,
            blendSrcAlpha,
            blendDstAlpha
        );

        glBlendEquationSeparate(
            blendEquationRGB,
            blendEquationAlpha
        );

        if (depthEnabled)
            glEnable(GL_DEPTH_TEST);
        else
            glDisable(GL_DEPTH_TEST);

        if (blendEnabled)
            glEnable(GL_BLEND);
        else
            glDisable(GL_BLEND);

        if (cullEnabled)
            glEnable(GL_CULL_FACE);
        else
            glDisable(GL_CULL_FACE);

        if (scissorEnabled)
            glEnable(GL_SCISSOR_TEST);
        else
            glDisable(GL_SCISSOR_TEST);
    }
};
