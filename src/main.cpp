#define GLFW_INCLUDE_NONE
#define GLM_ENABLE_EXPERIMENTAL

#include <GLFW/glfw3.h>
#include <GL/gl.h>
#include <GL/glext.h>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtx/quaternion.hpp>

#include <iostream>
#include <vector>
#include <array>
#include <random>
#include <string>
#include <algorithm>
#include <cmath>
#include <exception>
#include <stdexcept>
#include <utility>

#include "core/Camera.hpp"
#include "core/Shader.hpp"

#include "rendering/Mesh.hpp"
#include "rendering/Environment.hpp"
#include "rendering/Model.hpp"
#include "rendering/ShadowMap.hpp"
#include "rendering/BurnMask.hpp"
#include "rendering/HelicopterModel.hpp"
#include "rendering/FlightExtras.hpp"
#include "rendering/WaterBucket.hpp"
#include "rendering/CornerHUD.hpp"
#include "rendering/SkySystem.hpp"

#include "particles/FireSystem.hpp"
#include "particles/SmokeSystem.hpp"
#include "particles/WaterDropSystem.hpp"

#include "simulation/WildfireSimulation.hpp"


// ==================================================
// SETTINGS
// ==================================================

constexpr int WINDOW_WIDTH = 1280;
constexpr int WINDOW_HEIGHT = 720;

constexpr float HELICOPTER_SCALE = 0.80f;
constexpr float SKID_OFFSET = 0.035f;
constexpr float MAX_FLIGHT_HEIGHT = 65.0f;

constexpr float HELICOPTER_COLLISION_RADIUS = 4.2f;
constexpr float BUCKET_FLIGHT_CLEARANCE = 2.7f;


// ==================================================
// ENVIRONMENT LIGHTING
// ==================================================

struct Lighting
{
    glm::vec3 sunDirection;
    glm::vec3 sunColor;
    glm::vec3 skyColor;

    std::string name;
};


Lighting getLighting(int preset)
{
    // Morning.

    if (preset == 0)
    {
        return {
            {-1.0f, 0.50f, 0.45f},
            {1.0f, 0.84f, 0.65f},
            {0.72f, 0.77f, 0.85f},
            "Morning"
        };
    }

    // Evening.

    if (preset == 2)
    {
        return {
            {1.0f, 0.35f, -0.45f},
            {1.0f, 0.62f, 0.36f},
            {0.91f, 0.56f, 0.35f},
            "Evening"
        };
    }

    // NEW: Night.
    // Directional light represents moonlight.

    if (preset == 3)
    {
        return {
            {0.45f, 0.80f, -0.55f},
            {0.13f, 0.17f, 0.27f},
            {0.045f, 0.065f, 0.12f},
            "Night"
        };
    }

    // Midday.

    return {
        {-0.6f, 1.0f, 0.35f},
        {1.0f, 0.95f, 0.86f},
        {0.67f, 0.80f, 0.91f},
        "Midday"
    };
}


// ==================================================
// APPLICATION STATE
// ==================================================

enum class FlightView
{
    Chase = 0,
    Cockpit = 1,
    Orbit = 2
};


struct InputState
{
    Camera camera;

    bool firstMouse = true;
    bool mouseCaptured = true;

    bool shadowsEnabled = true;
    bool softShadows = false;

    bool fireEnabled = true;
    bool resetRequested = false;

    bool helicopterMode = false;
    bool fastSimulation = false;

    bool hudVisible = true;

    FlightView flightView = FlightView::Chase;

    float fireIntensity = 1.0f;

    float windSpeed = 0.7f;
    float windAngle = 21.0f;

    float chaseDistance = 11.0f;

    float orbitDistance = 12.0f;
    float orbitYaw = 45.0f;
    float orbitPitch = 25.0f;

    float cockpitYaw = 0.0f;
    float cockpitPitch = 0.0f;
    float cockpitZoom = 75.0f;

    int lightingPreset = 1;

    glm::vec3 fireCenter{
        18.0f, 2.0f, -25.0f
    };

    std::array<bool, GLFW_KEY_LAST + 1>
        previousKeys{};

    double lastX = WINDOW_WIDTH / 2.0;
    double lastY = WINDOW_HEIGHT / 2.0;
};


struct FlightState
{
    glm::vec3 position{0.0f};
    glm::vec3 velocity{0.0f};

    float yaw = 0.0f;
    float pitch = 0.0f;
    float roll = 0.0f;
};


struct TreeInstance
{
    glm::vec3 position;

    float scale;
    float rotation;
    float colorVariation;

    int modelIndex = 0;
};


std::string cameraModeName(const InputState& input)
{
    if (!input.helicopterMode)
        return "FREE CAMERA";

    switch (input.flightView)
    {
        case FlightView::Cockpit:
            return "COCKPIT";

        case FlightView::Orbit:
            return "ORBIT";

        default:
            return "CHASE";
    }
}


// ==================================================
// WIND
// ==================================================

glm::vec3 getWind(const InputState& input)
{
    float angle = glm::radians(input.windAngle);

    return {
        std::cos(angle) * input.windSpeed,
        0.0f,
        std::sin(angle) * input.windSpeed
    };
}


// ==================================================
// TERRAIN AND WATER
// ==================================================

bool overLake(float x, float z)
{
    return Environment::lakeDistance(x, z) < 1.0f;
}


float surfaceHeight(float x, float z)
{
    float height = Environment::heightAt(x, z);

    if (overLake(x, z))
    {
        height = std::max(
            height,
            Environment::WATER_LEVEL
        );
    }

    float padDistance = glm::length(
        glm::vec2(
            x - Environment::HELIPAD_X,
            z - Environment::HELIPAD_Z
        )
    );

    if (padDistance < 5.6f)
    {
        height = std::max(
            height,
            Environment::BASE_HEIGHT + 0.13f
        );
    }

    return height;
}


float flightFloor(
    float x,
    float z,
    bool bucketDeployed = false)
{
    float height =
        surfaceHeight(x, z) -
        SKID_OFFSET * HELICOPTER_SCALE;

    if (overLake(x, z))
        height += 1.1f;

    if (bucketDeployed)
    {
        height = std::max(
            height,
            surfaceHeight(x, z) +
                BUCKET_FLIGHT_CLEARANCE
        );
    }

    return height;
}


float helicopterAltitude(const FlightState& flight)
{
    return std::max(
        0.0f,

        flight.position.y +
        SKID_OFFSET * HELICOPTER_SCALE -

        surfaceHeight(
            flight.position.x,
            flight.position.z
        )
    );
}


bool isAirborne(const FlightState& flight)
{
    return
        overLake(
            flight.position.x,
            flight.position.z
        ) ||

        helicopterAltitude(flight) > 0.15f;
}


// ==================================================
// HELICOPTER INITIAL STATE
// ==================================================

FlightState createFlightState()
{
    FlightState flight;

    flight.position.x = Environment::HELIPAD_X;
    flight.position.z = Environment::HELIPAD_Z;

    flight.position.y = flightFloor(
        flight.position.x,
        flight.position.z
    );

    float dx =
        Environment::LAKE_X -
        flight.position.x;

    float dz =
        Environment::LAKE_Z -
        flight.position.z;

    flight.yaw =
        glm::degrees(std::atan2(dx, dz));

    return flight;
}


glm::vec3 helicopterForward(const FlightState& flight)
{
    float angle = glm::radians(flight.yaw);

    return {
        std::sin(angle),
        0.0f,
        std::cos(angle)
    };
}


glm::vec3 helicopterRight(const FlightState& flight)
{
    return glm::normalize(
        glm::cross(
            helicopterForward(flight),
            glm::vec3(0.0f, 1.0f, 0.0f)
        )
    );
}


glm::mat4 helicopterTransform(const FlightState& flight)
{
    glm::mat4 matrix(1.0f);

    matrix = glm::translate(matrix, flight.position);

    matrix = glm::rotate(
        matrix,
        glm::radians(flight.yaw),
        glm::vec3(0.0f, 1.0f, 0.0f)
    );

    matrix = glm::rotate(
        matrix,
        glm::radians(flight.pitch),
        glm::vec3(1.0f, 0.0f, 0.0f)
    );

    matrix = glm::rotate(
        matrix,
        glm::radians(flight.roll),
        glm::vec3(0.0f, 0.0f, 1.0f)
    );

    return glm::scale(
        matrix,
        glm::vec3(HELICOPTER_SCALE)
    );
}


// ==================================================
// OBSTACLE COLLISION
// ==================================================

float treeHeight(const TreeInstance& tree)
{
    float height = 4.3f * tree.scale;

    if (tree.modelIndex == 3)
        height *= 0.9f;

    return height;
}


float buildingDistance(float x, float z)
{
    constexpr float BUILDING_X = -28.0f;
    constexpr float BUILDING_Z = 32.0f;

    float dx = std::max(
        std::abs(x - BUILDING_X) - 3.20f,
        0.0f
    );

    float dz = std::max(
        std::abs(z - BUILDING_Z) - 2.45f,
        0.0f
    );

    return std::sqrt(dx * dx + dz * dz);
}


float obstacleTop(
    float x,
    float z,
    const std::vector<TreeInstance>& forest)
{
    float highest = -10000.0f;

    for (const auto& tree : forest)
    {
        float radius =
            HELICOPTER_COLLISION_RADIUS +
            tree.scale * 1.10f;

        float dx = x - tree.position.x;
        float dz = z - tree.position.z;

        if (dx * dx + dz * dz < radius * radius)
        {
            highest = std::max(
                highest,
                tree.position.y +
                    treeHeight(tree) + 0.18f
            );
        }
    }

    if (buildingDistance(x, z) <
        HELICOPTER_COLLISION_RADIUS)
    {
        highest = std::max(
            highest,
            Environment::BASE_HEIGHT + 3.50f
        );
    }

    return highest;
}


float collisionScore(
    const glm::vec3& position,
    const std::vector<TreeInstance>& forest)
{
    float score = 0.0f;

    for (const auto& tree : forest)
    {
        float top =
            tree.position.y +
            treeHeight(tree) + 0.18f;

        if (position.y >= top)
            continue;

        float radius =
            HELICOPTER_COLLISION_RADIUS +
            tree.scale * 1.10f;

        float dx = position.x - tree.position.x;
        float dz = position.z - tree.position.z;

        float distance =
            std::sqrt(dx * dx + dz * dz);

        score += std::max(
            0.0f,
            radius - distance
        );
    }

    if (position.y <
        Environment::BASE_HEIGHT + 3.50f)
    {
        score += std::max(
            0.0f,

            HELICOPTER_COLLISION_RADIUS -
                buildingDistance(
                    position.x,
                    position.z
                )
        );
    }

    return score;
}


// ==================================================
// FLIGHT PHYSICS
// ==================================================

bool updateFlight(
    GLFWwindow* window,
    const InputState& input,
    FlightState& flight,
    const HelicopterModel& helicopter,
    const std::vector<TreeInstance>& forest,
    bool bucketDeployed,
    float dt)
{
    auto pressed = [&](int key)
    {
        return glfwGetKey(window, key) == GLFW_PRESS;
    };

    float forwardInput = 0.0f;
    float sidewaysInput = 0.0f;
    float verticalInput = 0.0f;
    float yawInput = 0.0f;

    bool fast = false;

    bool ready =
        helicopter.isEngineRunning() &&
        helicopter.getRPM() >= 240.0f;

    if (input.helicopterMode && ready)
    {
        forwardInput =
            float(pressed(GLFW_KEY_W)) -
            float(pressed(GLFW_KEY_S));

        sidewaysInput =
            float(pressed(GLFW_KEY_D)) -
            float(pressed(GLFW_KEY_A));

        verticalInput =
            float(pressed(GLFW_KEY_SPACE)) -
            float(pressed(GLFW_KEY_LEFT_CONTROL));

        yawInput =
            float(pressed(GLFW_KEY_Q)) -
            float(pressed(GLFW_KEY_E));

        fast = pressed(GLFW_KEY_LEFT_SHIFT);
    }

    bool airborne = isAirborne(flight);

    float response =
        1.0f - std::exp(-3.0f * dt);

    if (airborne)
    {
        flight.yaw += yawInput * 65.0f * dt;

        flight.yaw = std::fmod(
            flight.yaw + 360.0f,
            360.0f
        );
    }

    glm::vec3 direction =
        helicopterForward(flight) * forwardInput +
        helicopterRight(flight) * sidewaysInput;

    if (glm::length(direction) > 1.0f)
        direction = glm::normalize(direction);

    float speed = fast ? 14.0f : 8.0f;

    if (bucketDeployed)
        speed *= 0.80f;

    glm::vec3 targetVelocity(0.0f);

    if (airborne)
        targetVelocity = direction * speed;

    targetVelocity.y =
        verticalInput * (fast ? 5.0f : 3.0f);

    flight.velocity = glm::mix(
        flight.velocity,
        targetVelocity,
        response
    );

    if (!airborne)
    {
        flight.velocity.x = 0.0f;
        flight.velocity.z = 0.0f;
    }

    bool collisionBlocked = false;


    // Vertical collision.

    float groundFloor = flightFloor(
        flight.position.x,
        flight.position.z,
        bucketDeployed
    );

    float top = obstacleTop(
        flight.position.x,
        flight.position.z,
        forest
    );

    float minimumY = groundFloor;

    if (flight.position.y >= top)
    {
        minimumY = std::max(minimumY, top);
    }
    else if (airborne && top > -9999.0f)
    {
        minimumY = std::max(
            minimumY,
            flight.position.y
        );
    }

    float nextY =
        flight.position.y +
        flight.velocity.y * dt;

    if (nextY < minimumY)
    {
        if (flight.velocity.y < 0.0f &&
            minimumY > groundFloor + 0.01f)
        {
            collisionBlocked = true;
        }

        nextY = minimumY;

        if (flight.velocity.y < 0.0f)
            flight.velocity.y = 0.0f;
    }

    if (nextY > MAX_FLIGHT_HEIGHT)
    {
        nextY = MAX_FLIGHT_HEIGHT;

        if (flight.velocity.y > 0.0f)
            flight.velocity.y = 0.0f;
    }

    flight.position.y = nextY;


    // Horizontal collision.

    auto tryMovement = [&](glm::vec3 candidate)
    {
        candidate.x = std::clamp(
            candidate.x, -70.0f, 70.0f
        );

        candidate.z = std::clamp(
            candidate.z, -70.0f, 70.0f
        );

        float candidateFloor = flightFloor(
            candidate.x,
            candidate.z,
            bucketDeployed
        );

        if (candidate.y < candidateFloor - 0.025f)
            return false;

        float previousScore =
            collisionScore(flight.position, forest);

        float nextScore =
            collisionScore(candidate, forest);

        if (nextScore > 0.0001f &&
            nextScore >= previousScore - 0.0001f)
        {
            return false;
        }

        flight.position = candidate;

        return true;
    };


    if (std::abs(flight.velocity.x) > 0.0001f)
    {
        glm::vec3 candidate = flight.position;

        candidate.x += flight.velocity.x * dt;

        if (!tryMovement(candidate))
        {
            flight.velocity.x = 0.0f;
            collisionBlocked = true;
        }
    }


    if (std::abs(flight.velocity.z) > 0.0001f)
    {
        glm::vec3 candidate = flight.position;

        candidate.z += flight.velocity.z * dt;

        if (!tryMovement(candidate))
        {
            flight.velocity.z = 0.0f;
            collisionBlocked = true;
        }
    }


    // Helicopter tilt.

    float tiltFactor = std::clamp(
        helicopterAltitude(flight) / 3.0f,
        0.0f,
        1.0f
    );

    float forwardSpeed = glm::dot(
        flight.velocity,
        helicopterForward(flight)
    );

    float sidewaysSpeed = glm::dot(
        flight.velocity,
        helicopterRight(flight)
    );

    flight.pitch = glm::mix(
        flight.pitch,

        std::clamp(
            forwardSpeed / speed,
            -1.0f, 1.0f
        ) * 10.0f * tiltFactor,

        response
    );

    flight.roll = glm::mix(
        flight.roll,

        std::clamp(
            sidewaysSpeed / speed,
            -1.0f, 1.0f
        ) * 12.0f * tiltFactor,

        response
    );

    return collisionBlocked;
}


// ==================================================
// WATER COLLISION WITH TREE CYLINDERS
// ==================================================

bool segmentCylinder(
    const glm::vec3& start,
    const glm::vec3& end,
    const glm::vec3& base,
    float height,
    float radius,
    float& hitTime)
{
    glm::vec3 delta = end - start;

    float ox = start.x - base.x;
    float oz = start.z - base.z;

    float a =
        delta.x * delta.x +
        delta.z * delta.z;

    float b =
        2.0f *
        (ox * delta.x + oz * delta.z);

    float c =
        ox * ox + oz * oz - radius * radius;

    float enter = 0.0f;
    float leave = 1.0f;

    if (a < 0.0000001f)
    {
        if (c > 0.0f)
            return false;
    }
    else
    {
        float discriminant =
            b * b - 4.0f * a * c;

        if (discriminant < 0.0f)
            return false;

        float root = std::sqrt(discriminant);

        float t0 = (-b - root) / (2.0f * a);
        float t1 = (-b + root) / (2.0f * a);

        enter = std::max(enter, t0);
        leave = std::min(leave, t1);
    }

    if (std::abs(delta.y) < 0.000001f)
    {
        if (start.y < base.y ||
            start.y > base.y + height)
        {
            return false;
        }
    }
    else
    {
        float t0 =
            (base.y - start.y) / delta.y;

        float t1 =
            (base.y + height - start.y) / delta.y;

        if (t0 > t1)
            std::swap(t0, t1);

        enter = std::max(enter, t0);
        leave = std::min(leave, t1);
    }

    if (enter > leave ||
        enter > 1.0f ||
        leave < 0.0f)
    {
        return false;
    }

    hitTime = std::clamp(enter, 0.0f, 1.0f);

    return true;
}


// ==================================================
// WATER IMPACT DETECTION
// ==================================================

bool traceWaterImpact(
    const glm::vec3& start,
    const glm::vec3& end,
    const std::vector<TreeInstance>& forest,
    const WildfireSimulation& simulation,
    WaterDropSystem::Impact& impact)
{
    if (std::abs(end.x) > 80.0f ||
        std::abs(end.z) > 80.0f)
    {
        return false;
    }

    float closest = 2.0f;

    int treeIndex = -1;


    // Terrain and lake impact.

    float ground = surfaceHeight(end.x, end.z);

    if (end.y <= ground)
    {
        float low = 0.0f;
        float high = 1.0f;

        for (int i = 0; i < 8; ++i)
        {
            float middle = (low + high) * 0.5f;

            glm::vec3 p =
                glm::mix(start, end, middle);

            float h = surfaceHeight(p.x, p.z);

            if (p.y > h)
                low = middle;
            else
                high = middle;
        }

        closest = high;
    }


    // Emergency station roof.

    float roofHeight =
        Environment::BASE_HEIGHT + 3.30f;

    if (start.y >= roofHeight &&
        end.y <= roofHeight &&
        start.y - end.y > 0.000001f)
    {
        float t =
            (start.y - roofHeight) /
            (start.y - end.y);

        glm::vec3 p = glm::mix(start, end, t);

        if (buildingDistance(p.x, p.z) < 0.001f)
            closest = std::min(closest, t);
    }


    // Tree collision.

    const auto& states = simulation.getTrees();

    float minimumX = std::min(start.x, end.x);
    float maximumX = std::max(start.x, end.x);

    float minimumZ = std::min(start.z, end.z);
    float maximumZ = std::max(start.z, end.z);

    float minimumY = std::min(start.y, end.y);

    for (std::size_t i = 0; i < forest.size(); ++i)
    {
        const auto& tree = forest[i];

        bool burnt =
            states[i].state == TreeState::Burnt;

        float radius =
            tree.scale * (burnt ? 0.25f : 1.10f);

        float height =
            treeHeight(tree) *
            (burnt ? 0.85f : 1.0f);

        if (
            tree.position.x + radius < minimumX ||
            tree.position.x - radius > maximumX ||
            tree.position.z + radius < minimumZ ||
            tree.position.z - radius > maximumZ ||
            tree.position.y + height < minimumY
        )
        {
            continue;
        }

        float t = 0.0f;

        if (segmentCylinder(
                start,
                end,
                tree.position,
                height,
                radius,
                t
            ) && t < closest)
        {
            closest = t;
            treeIndex = static_cast<int>(i);
        }
    }

    if (closest > 1.0f)
        return false;

    impact.position = glm::mix(start, end, closest);

    impact.position.y += 0.015f;

    impact.treeIndex = treeIndex;

    return true;
}


// ==================================================
// CAMERA SYSTEM
// ==================================================

void setCameraView(
    Camera& camera,
    glm::vec3 position,
    glm::vec3 target,
    float zoom)
{
    camera.Position = position;

    glm::vec3 direction =
        glm::normalize(target - position);

    camera.Yaw = glm::degrees(
        std::atan2(direction.z, direction.x)
    );

    camera.Pitch = glm::degrees(
        std::asin(
            std::clamp(direction.y, -1.0f, 1.0f)
        )
    );

    camera.Zoom = zoom;

    camera.MovementSpeed = 14.0f;

    camera.processMouseMovement(0.0f, 0.0f);
}


void resetCamera(Camera& camera)
{
    setCameraView(
        camera,
        {0.0f, 38.0f, 78.0f},
        {0.0f, 0.0f, 0.0f},
        60.0f
    );
}


void inspectHelicopter(
    Camera& camera,
    const FlightState& flight)
{
    glm::vec3 target =
        flight.position +
        glm::vec3(0.0f, 1.0f, 0.0f);

    glm::vec3 position =
        target +
        helicopterForward(flight) * 8.0f +
        helicopterRight(flight) * 7.0f +
        glm::vec3(0.0f, 5.0f, 0.0f);

    position.y = std::max(
        position.y,
        surfaceHeight(position.x, position.z) + 1.0f
    );

    setCameraView(camera, position, target, 50.0f);
}


// ==================================================
// CHASE CAMERA
// ==================================================

void updateChaseCamera(
    InputState& input,
    const FlightState& flight,
    bool bucketDeployed)
{
    glm::vec3 forward = helicopterForward(flight);

    float targetHeight =
        bucketDeployed ? -1.5f : 1.3f;

    glm::vec3 target =
        flight.position +
        forward * 1.0f +
        glm::vec3(0.0f, targetHeight, 0.0f);

    float distance = input.chaseDistance;

    if (bucketDeployed)
        distance = std::max(distance, 16.0f);

    glm::vec3 position =
        flight.position -
        forward * distance +
        glm::vec3(0.0f, 5.0f, 0.0f);

    position.y = std::max(
        position.y,

        surfaceHeight(
            position.x,
            position.z
        ) + 1.5f
    );

    setCameraView(
        input.camera,
        position,
        target,
        bucketDeployed ? 65.0f : 55.0f
    );
}


// ==================================================
// COCKPIT CAMERA
// ==================================================

void updateCockpitCamera(
    InputState& input,
    const glm::mat4& helicopterRoot)
{
    glm::vec3 eye = glm::vec3(
        helicopterRoot *
        glm::vec4(-0.36f, 1.73f, 0.86f, 1.0f)
    );

    float yaw = glm::radians(input.cockpitYaw);
    float pitch = glm::radians(input.cockpitPitch);

    glm::vec3 localDirection(
        -std::sin(yaw) * std::cos(pitch),
        std::sin(pitch),
        std::cos(yaw) * std::cos(pitch)
    );

    glm::vec3 direction = glm::normalize(
        glm::vec3(
            helicopterRoot *
            glm::vec4(localDirection, 0.0f)
        )
    );

    setCameraView(
        input.camera,
        eye,
        eye + direction,
        input.cockpitZoom
    );
}


// ==================================================
// ORBIT CAMERA
// ==================================================

void updateOrbitCamera(
    InputState& input,
    const FlightState& flight,
    bool bucketDeployed)
{
    glm::vec3 forward = helicopterForward(flight);
    glm::vec3 right = helicopterRight(flight);

    float yaw = glm::radians(input.orbitYaw);
    float pitch = glm::radians(input.orbitPitch);

    glm::vec3 horizontal =
        forward * std::cos(yaw) +
        right * std::sin(yaw);

    glm::vec3 target =
        flight.position +
        glm::vec3(
            0.0f,
            bucketDeployed ? -1.5f : 1.3f,
            0.0f
        );

    float distance = input.orbitDistance;

    if (bucketDeployed)
        distance = std::max(distance, 13.0f);

    glm::vec3 position =
        target +
        horizontal * distance * std::cos(pitch) +
        glm::vec3(
            0.0f,
            distance * std::sin(pitch),
            0.0f
        );

    position.y = std::max(
        position.y,

        surfaceHeight(
            position.x,
            position.z
        ) + 0.8f
    );

    setCameraView(
        input.camera,
        position,
        target,
        60.0f
    );
}


void updateFlightCamera(
    InputState& input,
    const FlightState& flight,
    const glm::mat4& helicopterRoot,
    bool bucketDeployed)
{
    if (!input.helicopterMode)
        return;

    switch (input.flightView)
    {
        case FlightView::Cockpit:

            updateCockpitCamera(
                input,
                helicopterRoot
            );

            break;

        case FlightView::Orbit:

            updateOrbitCamera(
                input,
                flight,
                bucketDeployed
            );

            break;

        default:

            updateChaseCamera(
                input,
                flight,
                bucketDeployed
            );

            break;
    }
}


// ==================================================
// GLFW CALLBACKS
// ==================================================

void framebufferSizeCallback(
    GLFWwindow*,
    int width,
    int height)
{
    glViewport(0, 0, width, height);
}


void mouseCallback(
    GLFWwindow* window,
    double xpos,
    double ypos)
{
    auto* input = static_cast<InputState*>(
        glfwGetWindowUserPointer(window)
    );

    if (!input || !input->mouseCaptured)
        return;

    if (input->firstMouse)
    {
        input->lastX = xpos;
        input->lastY = ypos;
        input->firstMouse = false;
    }

    float dx = float(xpos - input->lastX);
    float dy = float(input->lastY - ypos);

    input->lastX = xpos;
    input->lastY = ypos;

    if (!input->helicopterMode)
    {
        input->camera.processMouseMovement(dx, dy);

        return;
    }

    if (input->flightView == FlightView::Cockpit)
    {
        input->cockpitYaw = std::clamp(
            input->cockpitYaw + dx * 0.12f,
            -80.0f, 80.0f
        );

        input->cockpitPitch = std::clamp(
            input->cockpitPitch + dy * 0.12f,
            -45.0f, 45.0f
        );
    }

    if (input->flightView == FlightView::Orbit)
    {
        input->orbitYaw += dx * 0.15f;

        input->orbitPitch = std::clamp(
            input->orbitPitch + dy * 0.15f,
            -15.0f, 80.0f
        );
    }
}


void scrollCallback(
    GLFWwindow* window,
    double,
    double yOffset)
{
    auto* input = static_cast<InputState*>(
        glfwGetWindowUserPointer(window)
    );

    if (!input)
        return;

    float scroll = float(yOffset);

    if (!input->helicopterMode)
    {
        if (input->mouseCaptured)
        {
            input->camera.processMouseScroll(scroll);
        }

        return;
    }

    switch (input->flightView)
    {
        case FlightView::Cockpit:

            input->cockpitZoom = std::clamp(
                input->cockpitZoom - scroll * 3.0f,
                45.0f, 90.0f
            );

            break;

        case FlightView::Orbit:

            input->orbitDistance = std::clamp(
                input->orbitDistance - scroll,
                6.0f, 28.0f
            );

            break;

        default:

            input->chaseDistance = std::clamp(
                input->chaseDistance - scroll,
                8.0f, 28.0f
            );

            break;
    }
}


// ==================================================
// KEYBOARD INPUT
// ==================================================

void processInput(
    GLFWwindow* window,
    InputState& input,
    FlightState& flight,
    HelicopterModel& helicopter,
    WaterBucket& bucket,
    float dt)
{
    auto pressed = [&](int key)
    {
        return glfwGetKey(window, key) == GLFW_PRESS;
    };

    auto hit = [&](int key)
    {
        bool current = pressed(key);

        bool result =
            current && !input.previousKeys[key];

        input.previousKeys[key] = current;

        return result;
    };


    if (pressed(GLFW_KEY_ESCAPE))
        glfwSetWindowShouldClose(window, true);


    // Flight and camera modes.

    if (hit(GLFW_KEY_H))
    {
        input.helicopterMode = !input.helicopterMode;

        input.firstMouse = true;

        std::cout
            << "Mode: "
            << cameraModeName(input)
            << '\n';
    }

    if (hit(GLFW_KEY_C) && input.helicopterMode)
    {
        int mode =
            (int(input.flightView) + 1) % 3;

        input.flightView = FlightView(mode);

        input.firstMouse = true;

        input.cockpitYaw = 0.0f;
        input.cockpitPitch = 0.0f;
    }


    // Engine.

    if (hit(GLFW_KEY_I))
    {
        if (helicopter.isEngineRunning() &&
            isAirborne(flight))
        {
            std::cout
                << "Land before stopping engine.\n";
        }
        else
        {
            helicopter.toggleEngine();
        }
    }


    // Bucket.

    if (hit(GLFW_KEY_B) && input.helicopterMode)
    {
        bucket.toggle(
            helicopter.isEngineRunning() &&
                helicopter.getRPM() >= 240.0f,

            helicopterAltitude(flight)
        );
    }


    // HUD.

    if (hit(GLFW_KEY_F11))
        input.hudVisible = !input.hudVisible;


    auto leaveFlightMode = [&]()
    {
        input.helicopterMode = false;
        input.firstMouse = true;
    };


    // Camera presets.

    bool reset = hit(GLFW_KEY_R);
    bool overview = hit(GLFW_KEY_1);

    if (reset || overview)
    {
        leaveFlightMode();

        resetCamera(input.camera);
    }

    if (hit(GLFW_KEY_2))
    {
        leaveFlightMode();

        inspectHelicopter(input.camera, flight);
    }

    if (hit(GLFW_KEY_3))
    {
        leaveFlightMode();

        setCameraView(
            input.camera,

            {30.0f, 12.0f, 43.0f},

            {
                Environment::LAKE_X,
                Environment::WATER_LEVEL,
                Environment::LAKE_Z
            },

            60.0f
        );
    }

    if (hit(GLFW_KEY_4))
    {
        leaveFlightMode();

        setCameraView(
            input.camera,

            input.fireCenter +
                glm::vec3(9.0f, 10.0f, 21.0f),

            input.fireCenter +
                glm::vec3(0.0f, 2.0f, 0.0f),

            55.0f
        );
    }

    if (hit(GLFW_KEY_5))
    {
        leaveFlightMode();

        setCameraView(
            input.camera,

            input.fireCenter +
                glm::vec3(24.0f, 22.0f, 40.0f),

            input.fireCenter +
                glm::vec3(0.0f, 7.0f, 0.0f),

            60.0f
        );
    }


    // Free camera.

    if (!input.helicopterMode)
    {
        bool fast = pressed(GLFW_KEY_LEFT_SHIFT);

        auto move = [&](int key, CameraMovement direction)
        {
            if (pressed(key))
            {
                input.camera.processKeyboard(
                    direction,
                    dt,
                    fast
                );
            }
        };

        move(GLFW_KEY_W, CameraMovement::Forward);
        move(GLFW_KEY_S, CameraMovement::Backward);

        move(GLFW_KEY_A, CameraMovement::Left);
        move(GLFW_KEY_D, CameraMovement::Right);

        move(GLFW_KEY_SPACE, CameraMovement::Up);

        move(
            GLFW_KEY_LEFT_CONTROL,
            CameraMovement::Down
        );

        input.camera.Position.x = std::clamp(
            input.camera.Position.x,
            -79.0f, 79.0f
        );

        input.camera.Position.z = std::clamp(
            input.camera.Position.z,
            -79.0f, 79.0f
        );

        float ground = surfaceHeight(
            input.camera.Position.x,
            input.camera.Position.z
        );

        input.camera.Position.y = std::clamp(
            input.camera.Position.y,
            ground + 0.8f,
            150.0f
        );
    }


    // ==========================================
    // ENVIRONMENT AND TIME OF DAY
    // ==========================================

    if (hit(GLFW_KEY_F1))
        input.shadowsEnabled = !input.shadowsEnabled;

    if (hit(GLFW_KEY_F2))
        input.lightingPreset = 0;

    if (hit(GLFW_KEY_F3))
        input.lightingPreset = 1;

    if (hit(GLFW_KEY_F4))
        input.lightingPreset = 2;

    // NEW: Night mode.

    if (hit(GLFW_KEY_F12))
        input.lightingPreset = 3;


    // Wildfire controls.

    if (hit(GLFW_KEY_F5))
        input.fireEnabled = !input.fireEnabled;

    if (hit(GLFW_KEY_F6))
    {
        input.fireIntensity = std::max(
            0.25f,
            input.fireIntensity - 0.25f
        );
    }

    if (hit(GLFW_KEY_F7))
    {
        input.fireIntensity = std::min(
            2.0f,
            input.fireIntensity + 0.25f
        );
    }

    if (hit(GLFW_KEY_F8))
        input.softShadows = !input.softShadows;

    if (hit(GLFW_KEY_F9))
        input.resetRequested = true;

    if (hit(GLFW_KEY_F10))
        input.fastSimulation = !input.fastSimulation;


    // Wind controls.

    if (hit(GLFW_KEY_UP))
    {
        input.windSpeed = std::min(
            5.0f,
            input.windSpeed + 0.25f
        );
    }

    if (hit(GLFW_KEY_DOWN))
    {
        input.windSpeed = std::max(
            0.0f,
            input.windSpeed - 0.25f
        );
    }

    if (hit(GLFW_KEY_LEFT))
    {
        input.windAngle = std::fmod(
            input.windAngle + 345.0f,
            360.0f
        );
    }

    if (hit(GLFW_KEY_RIGHT))
    {
        input.windAngle = std::fmod(
            input.windAngle + 15.0f,
            360.0f
        );
    }

    if (hit(GLFW_KEY_0))
    {
        input.windSpeed = 0.7f;
        input.windAngle = 21.0f;
    }


    // Mouse capture.

    if (hit(GLFW_KEY_TAB))
    {
        input.mouseCaptured = !input.mouseCaptured;

        glfwSetInputMode(
            window,

            GLFW_CURSOR,

            input.mouseCaptured
                ? GLFW_CURSOR_DISABLED
                : GLFW_CURSOR_NORMAL
        );

        input.firstMouse = true;
    }
}


// ==================================================
// FOREST GENERATION
// ==================================================

bool validForestPosition(float x, float z)
{
    if (Environment::lakeDistance(x, z) < 1.30f)
        return false;

    float baseDistance = glm::length(
        glm::vec2(
            x - Environment::BASE_X,
            z - Environment::BASE_Z
        )
    );

    if (baseDistance < 18.0f)
        return false;

    if (Environment::isNearRoad(x, z))
        return false;

    return
        Environment::heightAt(x, z) <= 14.0f &&
        Environment::normalAt(x, z).y >= 0.76f;
}


std::vector<TreeInstance> generateForest()
{
    std::vector<TreeInstance> forest;

    std::mt19937 rng(42);

    std::uniform_real_distribution<float>
        offset(-1.6f, 1.6f),
        scale(0.85f, 1.65f),
        rotation(0.0f, 360.0f),
        color(0.75f, 1.25f);

    for (int gx = -60; gx <= 60; gx += 5)
    {
        for (int gz = -55; gz <= 50; gz += 5)
        {
            float x = gx + offset(rng);
            float z = gz + offset(rng);

            if (!validForestPosition(x, z))
                continue;

            if (std::abs(x) < 9.0f && z > 40.0f)
                continue;

            TreeInstance tree;

            tree.position = {
                x,
                Environment::heightAt(x, z),
                z
            };

            tree.scale = scale(rng);
            tree.rotation = rotation(rng);
            tree.colorVariation = color(rng);

            tree.modelIndex =
                forest.size() % 5 == 0
                    ? 3
                    : int(forest.size() % 3);

            forest.push_back(tree);
        }
    }

    return forest;
}


// ==================================================
// TRANSFORMATION AND MESH DRAWING
// ==================================================

glm::mat4 createTransform(
    glm::vec3 position,
    float rotation,
    glm::vec3 scale)
{
    glm::mat4 matrix(1.0f);

    matrix = glm::translate(matrix, position);

    matrix = glm::rotate(
        matrix,
        glm::radians(rotation),
        glm::vec3(0.0f, 1.0f, 0.0f)
    );

    return glm::scale(matrix, scale);
}


void drawObject(
    const Mesh& mesh,
    const Shader& shader,
    glm::vec3 position,
    glm::vec3 scale,
    glm::vec3 color,
    float material = 0.0f)
{
    shader.setMat4(
        "uModel",

        createTransform(
            position,
            0.0f,
            scale
        )
    );

    shader.setVec3("uColor", color);

    shader.setFloat("uMaterial", material);

    mesh.draw();
}


// ==================================================
// TREE COLORS
// ==================================================

glm::vec3 getTreeTint(TreeState state)
{
    switch (state)
    {
        case TreeState::Heating:
            return {0.90f, 0.65f, 0.22f};

        case TreeState::Burning:
            return {0.48f, 0.30f, 0.12f};

        case TreeState::Burnt:
            return {0.12f, 0.10f, 0.09f};

        default:
            return glm::vec3(1.0f);
    }
}


using TreeGroups = std::array<
    std::array<std::vector<glm::mat4>, 4>,
    4
>;


void prepareTreeGroups(
    const std::vector<TreeInstance>& forest,
    const WildfireSimulation& simulation,
    std::array<Model, 4>& treeModels,
    Model& deadTree,
    TreeGroups& groups)
{
    for (auto& stateGroup : groups)
    {
        for (auto& matrices : stateGroup)
            matrices.clear();
    }

    std::vector<glm::mat4> deadMatrices;

    const auto& states = simulation.getTrees();

    for (std::size_t i = 0; i < forest.size(); ++i)
    {
        const auto& tree = forest[i];

        TreeState state = states[i].state;

        float height = treeHeight(tree);

        glm::mat4 matrix = createTransform(
            tree.position,
            tree.rotation,
            glm::vec3(1.0f)
        );

        if (state == TreeState::Burnt &&
            deadTree.isLoaded())
        {
            matrix *= deadTree.fitHeight(
                height * 0.85f
            );

            deadMatrices.push_back(matrix);

            continue;
        }

        int index = tree.modelIndex;

        if (!treeModels[index].isLoaded())
            continue;

        matrix *= treeModels[index].fitHeight(height);

        groups[int(state)][index].push_back(matrix);
    }

    deadTree.setInstances(deadMatrices);
}


// ==================================================
// FALLBACK PROCEDURAL TREES
// ==================================================

void drawFallbackTree(
    const TreeInstance& tree,
    TreeState state,
    const Mesh& trunk,
    const Mesh& leaves,
    const Shader& shader)
{
    glm::vec3 tint = getTreeTint(state);

    glm::mat4 base = createTransform(
        tree.position,
        tree.rotation,
        glm::vec3(tree.scale)
    );

    shader.setFloat("uMaterial", 0.0f);

    shader.setMat4("uModel", base);

    shader.setVec3(
        "uColor",
        glm::vec3(0.30f, 0.19f, 0.09f) * tint
    );

    trunk.draw();

    if (state == TreeState::Burnt)
        return;

    for (int i = 0; i < 3; ++i)
    {
        float radius = 1.30f - i * 0.275f;

        float height = 2.1f - i * 0.25f;

        glm::mat4 matrix = glm::translate(
            base,
            glm::vec3(
                0.0f,
                0.8f + i * 0.8f,
                0.0f
            )
        );

        matrix = glm::scale(
            matrix,
            glm::vec3(radius, height, radius)
        );

        shader.setMat4("uModel", matrix);

        shader.setVec3(
            "uColor",

            glm::vec3(
                0.07f + i * 0.035f,
                0.25f + i * 0.065f,
                0.08f + i * 0.025f
            ) * tree.colorVariation * tint
        );

        leaves.draw();
    }
}


// ==================================================
// FOREST DECORATIONS
// ==================================================

std::vector<glm::mat4> generateDecorations(
    const Model& model,
    int count,
    float minimumHeight,
    float maximumHeight,
    unsigned int seed,
    const std::vector<TreeInstance>& forest)
{
    std::vector<glm::mat4> instances;

    if (!model.isLoaded())
        return instances;

    std::mt19937 rng(seed);

    std::uniform_real_distribution<float>
        xDistribution(-66.0f, 66.0f),

        zDistribution(-55.0f, 65.0f),

        sizeDistribution(
            minimumHeight,
            maximumHeight
        ),

        rotationDistribution(0.0f, 360.0f);

    int attempts = 0;

    while (
        int(instances.size()) < count &&
        attempts < count * 25
    )
    {
        ++attempts;

        float x = xDistribution(rng);
        float z = zDistribution(rng);

        if (!validForestPosition(x, z))
            continue;

        bool nearTree = false;

        for (const auto& tree : forest)
        {
            glm::vec2 difference(
                x - tree.position.x,
                z - tree.position.z
            );

            if (glm::length(difference) < 0.65f)
            {
                nearTree = true;
                break;
            }
        }

        if (nearTree)
            continue;

        glm::mat4 matrix = createTransform(
            {
                x,
                Environment::heightAt(x, z),
                z
            },

            rotationDistribution(rng),

            glm::vec3(1.0f)
        );

        matrix *= model.fitHeight(
            sizeDistribution(rng)
        );

        instances.push_back(matrix);
    }

    return instances;
}


// ==================================================
// LAKE
// ==================================================

void drawLake(
    const Mesh& disk,
    const Shader& shader)
{
    drawObject(
        disk,
        shader,

        {
            Environment::LAKE_X,
            Environment::WATER_LEVEL,
            Environment::LAKE_Z
        },

        {
            Environment::LAKE_RADIUS_X * 1.05f,
            1.0f,
            Environment::LAKE_RADIUS_Z * 1.05f
        },

        {0.1f, 0.4f, 0.6f},

        2.0f
    );
}


// ==================================================
// EMERGENCY BASE AND HELIPAD
// ==================================================

void drawEmergencyBase(
    const Mesh& cube,
    const Mesh& disk,
    const Shader& shader,
    bool shadowPass)
{
    float y = Environment::BASE_HEIGHT;

    float px = Environment::HELIPAD_X;
    float pz = Environment::HELIPAD_Z;

    glm::vec3 white(0.92f, 0.92f, 0.88f);

    if (!shadowPass)
    {
        drawObject(
            disk, shader,

            {
                Environment::BASE_X,
                y + 0.04f,
                Environment::BASE_Z
            },

            {11.0f, 1.0f, 11.0f},

            {0.43f, 0.42f, 0.36f}
        );

        drawObject(
            disk, shader,
            {px, y + 0.07f, pz},
            {5.6f, 1.0f, 5.6f},
            white
        );

        drawObject(
            disk, shader,
            {px, y + 0.085f, pz},
            {5.35f, 1.0f, 5.35f},
            {0.13f, 0.15f, 0.17f}
        );

        drawObject(
            cube, shader,
            {px - 1.5f, y + 0.11f, pz},
            {0.65f, 0.02f, 5.0f},
            white
        );

        drawObject(
            cube, shader,
            {px + 1.5f, y + 0.11f, pz},
            {0.65f, 0.02f, 5.0f},
            white
        );

        drawObject(
            cube, shader,
            {px, y + 0.11f, pz},
            {3.0f, 0.02f, 0.65f},
            white
        );
    }

    float bx = -28.0f;
    float bz = 32.0f;

    drawObject(
        cube, shader,
        {bx, y + 1.5f, bz},
        {6.0f, 3.0f, 4.5f},
        {0.72f, 0.70f, 0.62f}
    );

    drawObject(
        cube, shader,
        {bx, y + 3.15f, bz},
        {6.4f, 0.30f, 4.9f},
        {0.48f, 0.12f, 0.08f}
    );

    if (!shadowPass)
    {
        drawObject(
            cube, shader,
            {bx, y + 1.0f, bz + 2.28f},
            {1.1f, 2.0f, 0.06f},
            {0.19f, 0.21f, 0.23f}
        );

        for (int side : {-1, 1})
        {
            drawObject(
                cube, shader,

                {
                    bx + side * 1.9f,
                    y + 1.8f,
                    bz + 2.29f
                },

                {1.1f, 0.85f, 0.07f},

                {0.20f, 0.42f, 0.55f}
            );
        }
    }
}


// ==================================================
// AUTOMATIC FIRE LIGHTS
// ==================================================

struct FireLight
{
    glm::vec3 position{0.0f};

    float weight = 0.0f;
};


std::vector<FireLight> createFireLights(
    const WildfireSimulation& simulation)
{
    constexpr std::size_t MAX_LIGHTS = 8;

    std::vector<FireLight> lights;

    for (const auto& tree : simulation.getTrees())
    {
        if (tree.state != TreeState::Burning)
            continue;

        float weight = tree.intensity();

        if (weight <= 0.0001f)
            continue;

        glm::vec3 position =
            tree.position +
            glm::vec3(0.0f, 1.8f, 0.0f);

        if (lights.empty())
        {
            lights.push_back({position, weight});
            continue;
        }

        std::size_t nearest = 0;

        float distance =
            glm::length(
                position - lights[0].position
            );

        for (std::size_t i = 1;
             i < lights.size(); ++i)
        {
            float d = glm::length(
                position - lights[i].position
            );

            if (d < distance)
            {
                distance = d;
                nearest = i;
            }
        }

        if (distance > 5.0f &&
            lights.size() < MAX_LIGHTS)
        {
            lights.push_back({position, weight});
        }
        else
        {
            auto& light = lights[nearest];

            light.position =
                (
                    light.position * light.weight +
                    position * weight
                ) /

                (light.weight + weight);

            light.weight += weight;
        }
    }

    return lights;
}


// ==================================================
// SHADER CONFIGURATION
// ==================================================

void configureShader(
    const Shader& shader,
    const InputState& input,
    const glm::mat4& projection,
    const glm::mat4& view,
    const glm::mat4& lightSpace,
    const Lighting& lighting,
    bool shadowsEnabled,
    const std::vector<FireLight>& lights,
    float time)
{
    shader.use();

    shader.setMat4("uProjection", projection);

    shader.setMat4("uView", view);

    shader.setMat4(
        "uLightSpaceMatrix",
        lightSpace
    );

    shader.setVec3(
        "uCameraPosition",
        input.camera.Position
    );

    shader.setVec3(
        "uSunDirection",
        lighting.sunDirection
    );

    shader.setVec3(
        "uSunColor",
        lighting.sunColor
    );

    shader.setVec3(
        "uSkyColor",
        lighting.skyColor
    );

    shader.setBool(
        "uShadowsEnabled",
        shadowsEnabled
    );

    shader.setBool(
        "uSoftShadows",
        input.softShadows
    );

    shader.setFloat("uTime", time);

    glUniform1i(
        glGetUniformLocation(shader.ID, "uTexture"),
        0
    );

    glUniform1i(
        glGetUniformLocation(shader.ID, "uShadowMap"),
        1
    );

    glUniform1i(
        glGetUniformLocation(shader.ID, "uBurnMap"),
        2
    );

    int count =
        input.fireEnabled
            ? std::min(8, int(lights.size()))
            : 0;

    glUniform1i(
        glGetUniformLocation(shader.ID, "uFireCount"),
        count
    );

    for (int i = 0; i < count; ++i)
    {
        std::string index =
            "[" + std::to_string(i) + "]";

        float flicker =
            0.85f +

            0.15f *
            std::sin(time * 8.0f + i * 2.3f) +

            0.08f *
            std::sin(time * 17.0f + i * 1.7f);

        float power = std::min(
            10.0f,

            5.0f *
                std::sqrt(lights[i].weight) *
                input.fireIntensity *
                flicker
        );

        shader.setVec3(
            "uFirePositions" + index,
            lights[i].position
        );

        shader.setFloat(
            "uFirePowers" + index,
            power
        );
    }
}


// ==================================================
// MAIN APPLICATION
// ==================================================

int main()
{
    if (!glfwInit())
    {
        std::cerr << "GLFW initialization failed\n";

        return -1;
    }

    glfwWindowHint(
        GLFW_CONTEXT_VERSION_MAJOR, 3
    );

    glfwWindowHint(
        GLFW_CONTEXT_VERSION_MINOR, 3
    );

    glfwWindowHint(
        GLFW_OPENGL_PROFILE,
        GLFW_OPENGL_CORE_PROFILE
    );

    glfwWindowHint(GLFW_SAMPLES, 4);

    GLFWwindow* window = glfwCreateWindow(
        WINDOW_WIDTH,
        WINDOW_HEIGHT,

        "WildFireSimulator",

        nullptr,
        nullptr
    );

    if (!window)
    {
        glfwTerminate();

        return -1;
    }

    glfwMakeContextCurrent(window);

    glfwSwapInterval(1);

    glEnable(GL_DEPTH_TEST);
    glEnable(GL_MULTISAMPLE);

    glDisable(GL_CULL_FACE);


    InputState input;

    FlightState flight = createFlightState();

    resetCamera(input.camera);

    glfwSetWindowUserPointer(window, &input);

    glfwSetFramebufferSizeCallback(
        window,
        framebufferSizeCallback
    );

    glfwSetCursorPosCallback(
        window,
        mouseCallback
    );

    glfwSetScrollCallback(
        window,
        scrollCallback
    );

    glfwSetInputMode(
        window,
        GLFW_CURSOR,
        GLFW_CURSOR_DISABLED
    );

    int exitCode = 0;

    try
    {
        std::cout
            << "\n=================================\n"
            << "WildFireSimulator\n"
            << "Interactive Forest Wildfire and Aerial Firefighting\n"
            << "=================================\n";

        std::cout
            << "OpenGL: "
            << glGetString(GL_VERSION)
            << '\n';

        std::cout
            << "GPU: "
            << glGetString(GL_RENDERER)
            << '\n';


        // ======================================
        // LOAD SHADERS
        // ======================================

        const std::string shaders = WILDFIRE_SHADER_DIR;

        Shader sceneShader(
            shaders + "/scene.vert",
            shaders + "/scene.frag"
        );

        Shader modelShader(
            shaders + "/model.vert",
            shaders + "/model.frag"
        );

        Shader shadowSceneShader(
            shaders + "/shadow_scene.vert",
            shaders + "/shadow_scene.frag"
        );

        Shader shadowModelShader(
            shaders + "/shadow_model.vert",
            shaders + "/shadow_model.frag"
        );

        Shader fireShader(
            shaders + "/fire.vert",
            shaders + "/fire.frag"
        );

        Shader smokeShader(
            shaders + "/smoke.vert",
            shaders + "/smoke.frag"
        );

        Shader helicopterShader(
            shaders + "/model.vert",
            shaders + "/helicopter.frag"
        );


        // ======================================
        // NEW: PROCEDURAL SKY
        // ======================================

        SkySystem sky;

        std::cout
            << "Procedural sky initialized.\n"
            << "Animated clouds initialized.\n"
            << "Sun, moon and stars initialized.\n";


        // ======================================
        // SHADOWS AND BURN MASK
        // ======================================

        ShadowMap shadowMap(2048);

        BurnMask burnMask;

        if (!shadowMap.isReady())
            input.shadowsEnabled = false;


        // ======================================
        // PROCEDURAL GEOMETRY
        // ======================================

        Mesh terrain(
            Environment::createTerrain()
        );

        Mesh road(
            Environment::createRoad()
        );

        Mesh disk(
            Environment::createDisk(128)
        );

        Mesh cube(
            Environment::createCube()
        );

        Mesh trunk(
            createCylinder(0.17f, 1.7f, 16)
        );

        Mesh leaves(
            createCone(1.0f, 1.0f, 20)
        );


        // ======================================
        // ASSET PATHS
        // ======================================

        const std::string assets = WILDFIRE_ASSET_DIR;

        const std::string pack01 =
            assets +
            "/models/nature/pack_01/glTF/";

        const std::string pack02 =
            assets +
            "/models/nature/pack_02/Models/GLTF format/";


        // ======================================
        // TREE MODELS
        // ======================================

        std::array<Model, 4> treeModels;

        treeModels[0].load(
            pack01 + "Pine_1.gltf"
        );

        treeModels[1].load(
            pack01 + "Pine_2.gltf"
        );

        treeModels[2].load(
            pack01 + "Pine_3.gltf"
        );

        treeModels[3].load(
            pack01 + "CommonTree_1.gltf"
        );

        Model deadTree;

        deadTree.load(
            pack01 + "DeadTree_1.gltf"
        );

        std::vector<TreeInstance> forest =
            generateForest();


        // ======================================
        // BALANCED WILDFIRE SIMULATION
        // ======================================

        WildfireSimulation simulation;

        std::vector<glm::vec3> positions;

        for (const auto& tree : forest)
            positions.push_back(tree.position);

        simulation.initialize(positions);

        TreeGroups treeGroups;

        prepareTreeGroups(
            forest,
            simulation,
            treeModels,
            deadTree,
            treeGroups
        );

        burnMask.update(simulation);


        // ======================================
        // DECORATIONS
        // ======================================

        Model rock1, rock2, grass, bush, log;

        rock1.load(
            pack01 + "Rock_Medium_1.gltf"
        );

        rock2.load(
            pack01 + "Rock_Medium_2.gltf"
        );

        grass.load(
            pack01 + "Grass_Common_Short.gltf"
        );

        bush.load(
            pack01 + "Bush_Common.gltf"
        );

        log.load(
            pack02 + "log.glb"
        );

        rock1.setInstances(
            generateDecorations(
                rock1, 65,
                0.25f, 0.90f,
                101, forest
            )
        );

        rock2.setInstances(
            generateDecorations(
                rock2, 50,
                0.30f, 1.20f,
                102, forest
            )
        );

        grass.setInstances(
            generateDecorations(
                grass, 650,
                0.18f, 0.45f,
                103, forest
            )
        );

        bush.setInstances(
            generateDecorations(
                bush, 150,
                0.35f, 1.00f,
                104, forest
            )
        );

        log.setInstances(
            generateDecorations(
                log, 20,
                0.25f, 0.50f,
                105, forest
            )
        );


        // ======================================
        // HELICOPTER AND FIREFIGHTING
        // ======================================

        HelicopterModel helicopter;

        if (!helicopter.load(
            assets +
            "/models/helicopter/rescue_compatible.glb"))
        {
            throw std::runtime_error(
                "Could not load rescue helicopter"
            );
        }

        PilotModel pilot;

        CornerHUD hud;

        WaterBucket bucket;

        WaterDropSystem waterSystem;


        // ======================================
        // FIRE AND SMOKE
        // ======================================

        FireSystem fire;

        SmokeSystem smoke;

        std::vector<FireSystem::FireSource> sources;

        for (const auto& tree : forest)
        {
            FireSystem::FireSource source;

            source.position =
                tree.position +
                glm::vec3(0.0f, 0.15f, 0.0f);

            source.intensity = 0.0f;

            sources.push_back(source);
        }

        fire.setSources(sources);


        // ======================================
        // PROCEDURAL RENDERING
        // ======================================

        auto renderProcedural = [&](
            const Shader& shader,
            bool shadowPass)
        {
            drawObject(
                terrain,
                shader,

                glm::vec3(0.0f),
                glm::vec3(1.0f),

                {0.3f, 0.5f, 0.2f},

                1.0f
            );

            if (!shadowPass)
            {
                drawObject(
                    road,
                    shader,

                    glm::vec3(0.0f),
                    glm::vec3(1.0f),

                    {0.48f, 0.38f, 0.24f},

                    3.0f
                );

                drawLake(disk, shader);
            }

            drawEmergencyBase(
                cube,
                disk,
                shader,
                shadowPass
            );

            const auto& states =
                simulation.getTrees();

            for (std::size_t i = 0;
                 i < forest.size(); ++i)
            {
                const auto& tree = forest[i];

                TreeState state = states[i].state;

                if (state == TreeState::Burnt &&
                    deadTree.isLoaded())
                {
                    continue;
                }

                if (!treeModels[
                    tree.modelIndex
                ].isLoaded())
                {
                    drawFallbackTree(
                        tree,
                        state,
                        trunk,
                        leaves,
                        shader
                    );
                }
            }
        };


        // ======================================
        // GLTF MODEL RENDERING
        // ======================================

        auto renderModels = [&](
            const Shader& shader)
        {
            for (int state = 0; state < 4; ++state)
            {
                shader.setVec3(
                    "uTreeTint",

                    getTreeTint(TreeState(state))
                );

                for (int model = 0; model < 4; ++model)
                {
                    const auto& matrices =
                        treeGroups[state][model];

                    if (matrices.empty())
                        continue;

                    treeModels[model].setInstances(
                        matrices
                    );

                    treeModels[model].draw(shader);
                }
            }

            shader.setVec3(
                "uTreeTint",
                {0.20f, 0.17f, 0.15f}
            );

            deadTree.draw(shader);

            shader.setVec3(
                "uTreeTint",
                glm::vec3(1.0f)
            );

            rock1.draw(shader);
            rock2.draw(shader);
            grass.draw(shader);
            bush.draw(shader);
            log.draw(shader);
        };


        // ======================================
        // PRINT CONTROLS
        // ======================================

        std::cout
            << "\nAll simulator systems initialized.\n"

            << "\nTotal trees: "
            << forest.size()
            << "\n\n"

            << "HELICOPTER CONTROLS:\n"
            << "H     : Flight/free camera\n"
            << "C     : Chase/cockpit/orbit\n"
            << "I     : Start/stop engine\n"
            << "W/S   : Forward/backward\n"
            << "A/D   : Sideways flight\n"
            << "Q/E   : Turn left/right\n"
            << "Space : Ascend\n"
            << "Ctrl  : Descend\n"
            << "Shift : Faster flight\n"
            << "Mouse : Look around\n"
            << "Scroll: Zoom/distance\n"

            << "\nFIREFIGHTING:\n"
            << "B : Deploy/stow empty bucket\n"
            << "N : Lower cable\n"
            << "M : Raise cable\n"
            << "F : Hold to collect water\n"
            << "G : Hold to release water\n"

            << "\nCAMERA PRESETS:\n"
            << "1/R : Forest overview\n"
            << "2   : Helicopter inspection\n"
            << "3   : Lake\n"
            << "4   : Fire close-up\n"
            << "5   : Smoke overview\n"

            << "\nENVIRONMENT:\n"
            << "F1  : Toggle shadows\n"
            << "F2  : Morning\n"
            << "F3  : Midday\n"
            << "F4  : Evening\n"
            << "F5  : Suspend/resume wildfire\n"
            << "F6  : Decrease visual fire strength\n"
            << "F7  : Increase visual fire strength\n"
            << "F8  : Shadow quality\n"
            << "F9  : Reset wildfire\n"
            << "F10 : Simulation speed\n"
            << "F11 : Toggle HUD\n"
            << "F12 : Night\n"
            << "Arrows : Wind controls\n"
            << "0   : Reset wind\n"
            << "TAB : Mouse capture\n"
            << "ESC : Exit\n\n";


        // ======================================
        // FRAME TIMING
        // ======================================

        double lastFrame = glfwGetTime();

        double fpsLastTime = lastFrame;

        int frameCount = 0;

        int cachedShadowPreset = -1;

        bool shadowDirty = true;

        bool previousBucketDeployed = false;

        float lastBurnMaskUpdate = 0.0f;
        float lastShadowUpdate = -1.0f;

        float collisionNotice = 0.0f;

        int lastExtinguishingEvents = 0;


        // ======================================
        // MAIN RENDER LOOP
        // ======================================

        while (!glfwWindowShouldClose(window))
        {
            double currentFrame = glfwGetTime();

            float time = float(currentFrame);

            float dt = std::clamp(
                float(currentFrame - lastFrame),
                0.0f,
                0.1f
            );

            lastFrame = currentFrame;

            glfwPollEvents();


            // Input.

            processInput(
                window,
                input,
                flight,
                helicopter,
                bucket,
                dt
            );


            // ==================================
            // UPDATE HELICOPTER
            // ==================================

            FlightState previousFlight = flight;

            float previousRPM = helicopter.getRPM();

            helicopter.update(dt);

            bool blocked = updateFlight(
                window,
                input,
                flight,
                helicopter,
                forest,
                bucket.isDeployed(),
                dt
            );

            collisionNotice = std::max(
                0.0f,
                collisionNotice - dt
            );

            if (blocked)
                collisionNotice = 0.6f;

            glm::mat4 helicopterRoot =
                helicopterTransform(flight);

            glm::vec3 wind = getWind(input);


            // ==================================
            // UPDATE BUCKET
            // ==================================

            bool bucketControls =
                input.helicopterMode &&
                helicopter.isEngineRunning() &&
                helicopter.getRPM() >= 240.0f;

            auto pressed = [&](int key)
            {
                return
                    glfwGetKey(window, key) ==
                    GLFW_PRESS;
            };

            bool dropRequested =
                bucketControls &&
                pressed(GLFW_KEY_G);

            bucket.stopDropping();

            bucket.update(
                dt,

                helicopterRoot,

                flight.velocity,

                wind,

                bucketControls &&
                    pressed(GLFW_KEY_N),

                bucketControls &&
                    pressed(GLFW_KEY_M),

                bucketControls &&
                    pressed(GLFW_KEY_F) &&
                    !dropRequested,

                Environment::WATER_LEVEL,

                [](float x, float z)
                {
                    return surfaceHeight(x, z);
                },

                [](float x, float z)
                {
                    return Environment::lakeDistance(
                        x, z
                    );
                }
            );


            // ==================================
            // UPDATE SHADOW STATE
            // ==================================

            if (
                previousRPM > 0.0f ||

                helicopter.getRPM() > 0.0f ||

                bucket.isDeployed() ||

                bucket.isDeployed() !=
                    previousBucketDeployed ||

                glm::length(
                    flight.position -
                    previousFlight.position
                ) > 0.0001f ||

                std::abs(
                    flight.yaw -
                    previousFlight.yaw
                ) > 0.0001f ||

                std::abs(
                    flight.pitch -
                    previousFlight.pitch
                ) > 0.0001f ||

                std::abs(
                    flight.roll -
                    previousFlight.roll
                ) > 0.0001f
            )
            {
                shadowDirty = true;
            }

            previousBucketDeployed =
                bucket.isDeployed();


            // Active camera.

            updateFlightCamera(
                input,
                flight,
                helicopterRoot,
                bucket.isDeployed()
            );


            // ==================================
            // RESET WILDFIRE
            // ==================================

            bool treeStatesChanged = false;

            if (input.resetRequested)
            {
                simulation.reset();

                fire.clear();
                smoke.clear();
                waterSystem.clear();

                input.fireEnabled = true;
                input.resetRequested = false;

                lastBurnMaskUpdate = 0.0f;

                lastExtinguishingEvents = 0;

                treeStatesChanged = true;

                shadowDirty = true;

                std::cout << "Wildfire reset.\n";
            }


            // ==================================
            // RELEASE WATER
            // ==================================

            if (dropRequested &&
                bucket.isDeployed() &&
                !bucket.isSubmerged())
            {
                float requested =
                    bucket.requestedDischarge(dt);

                if (requested > 0.0f)
                {
                    float accepted =
                        waterSystem.emit(
                            requested,
                            bucket.getOutletPosition(),
                            flight.velocity
                        );

                    bucket.consumeWater(accepted);
                }
            }


            // ==================================
            // WATER IMPACT AND FIRE SUPPRESSION
            // ==================================

            auto beforeWater =
                simulation.getStatistics();

            waterSystem.update(
                dt,
                wind,

                [&](
                    const glm::vec3& start,
                    const glm::vec3& end,
                    WaterDropSystem::Impact& impact)
                {
                    return traceWaterImpact(
                        start,
                        end,
                        forest,
                        simulation,
                        impact
                    );
                },

                [&](
                    const WaterDropSystem::Impact& impact,
                    float litres)
                {
                    if (impact.treeIndex >= 0)
                    {
                        return simulation.applyWater(
                            static_cast<std::size_t>(
                                impact.treeIndex
                            ),

                            litres
                        );
                    }

                    if (overLake(
                        impact.position.x,
                        impact.position.z))
                    {
                        return false;
                    }

                    if (buildingDistance(
                            impact.position.x,
                            impact.position.z
                        ) < 0.001f &&

                        impact.position.y >
                            Environment::BASE_HEIGHT + 3.0f)
                    {
                        return false;
                    }

                    return simulation.applyWaterAt(
                        impact.position,
                        litres,
                        2.8f
                    );
                }
            );

            auto afterWater =
                simulation.getStatistics();

            if (
                beforeWater.healthy != afterWater.healthy ||
                beforeWater.heating != afterWater.heating ||
                beforeWater.burning != afterWater.burning ||
                beforeWater.burnt != afterWater.burnt
            )
            {
                treeStatesChanged = true;
            }


            // Extinguishing statistics.

            int events =
                simulation.getExtinguishingEvents();

            if (events > lastExtinguishingEvents)
            {
                std::cout
                    << "[FIRE EXTINGUISHED] Total: "
                    << events

                    << " | Water applied: "
                    << int(simulation.getAppliedWater())
                    << " L\n";

                lastExtinguishingEvents = events;
            }


            // ==================================
            // BALANCED WILDFIRE UPDATE
            // ==================================

            float simulationSpeed =
                input.fastSimulation ? 1.0f : 0.15f;

            if (input.fireEnabled)
            {
                if (simulation.update(
                    dt * simulationSpeed,
                    wind,
                    input.fireIntensity))
                {
                    treeStatesChanged = true;
                }
            }

            if (treeStatesChanged)
            {
                prepareTreeGroups(
                    forest,
                    simulation,
                    treeModels,
                    deadTree,
                    treeGroups
                );

                shadowDirty = true;
            }

            if (treeStatesChanged ||

                simulation.getTime() -
                    lastBurnMaskUpdate >= 0.5f)
            {
                burnMask.update(simulation);

                lastBurnMaskUpdate =
                    simulation.getTime();
            }


            // ==================================
            // FIRE SOURCE INTENSITIES
            // ==================================

            const auto& states =
                simulation.getTrees();

            float totalIntensity = 0.0f;

            glm::vec3 fireCenter(0.0f);

            int burningCount = 0;

            for (std::size_t i = 0;
                 i < states.size(); ++i)
            {
                float intensity =
                    states[i].intensity();

                fire.setSourceIntensity(i, intensity);

                totalIntensity += std::clamp(
                    intensity * input.fireIntensity,
                    0.0f,
                    2.0f
                );

                if (states[i].state == TreeState::Burning)
                {
                    fireCenter += states[i].position;

                    ++burningCount;
                }
            }

            if (burningCount > 0)
            {
                input.fireCenter =
                    fireCenter / float(burningCount);
            }


            // ==================================
            // PARTICLE PERFORMANCE BUDGET
            // ==================================

            float fireBudget = std::min(
                1.0f,

                4.0f /
                std::max(totalIntensity, 0.001f)
            );

            float smokeBudget = std::min(
                1.0f,

                3.0f /
                std::max(totalIntensity, 0.001f)
            );

            if (input.fireEnabled)
            {
                fire.update(
                    dt,
                    wind,
                    input.fireIntensity,
                    fireBudget
                );
            }
            else
            {
                fire.clear();
            }

            smoke.update(
                dt,
                time,
                wind,

                fire.getSources(),

                input.fireEnabled
                    ? input.fireIntensity
                    : 0.0f,

                smokeBudget
            );

            auto lights = createFireLights(simulation);

            auto stats = simulation.getStatistics();


            // ==================================
            // ENVIRONMENT LIGHTING
            // ==================================

            Lighting lighting =
                getLighting(input.lightingPreset);

            bool shadowsEnabled =
                input.shadowsEnabled &&
                shadowMap.isReady();

            glm::mat4 lightSpace =
                shadowMap.getLightSpaceMatrix(
                    lighting.sunDirection
                );


            // ==================================
            // WINDOW STATISTICS
            // ==================================

            ++frameCount;

            double elapsed =
                currentFrame - fpsLastTime;

            if (elapsed >= 1.0)
            {
                int fps = int(frameCount / elapsed);

                std::string title =
                    "WildFireSimulator | FPS: " +
                    std::to_string(fps) +
                    " | " + lighting.name;

                glfwSetWindowTitle(
                    window,
                    title.c_str()
                );

                frameCount = 0;
                fpsLastTime = currentFrame;
            }


            // ==================================
            // FRAMEBUFFER AND CAMERA MATRICES
            // ==================================

            int width, height;

            glfwGetFramebufferSize(
                window,
                &width,
                &height
            );

            if (width == 0 || height == 0)
            {
                glfwWaitEventsTimeout(0.05);

                continue;
            }

            bool cockpitView =
                input.helicopterMode &&
                input.flightView == FlightView::Cockpit;

            glm::mat4 projection = glm::perspective(
                glm::radians(input.camera.Zoom),

                float(width) / float(height),

                cockpitView ? 0.015f : 0.1f,

                350.0f
            );

            glm::mat4 view =
                input.camera.getViewMatrix();


            // ==================================
            // PASS 1: SHADOW MAP
            // ==================================

            bool lightingChanged =
                cachedShadowPreset !=
                input.lightingPreset;

            bool shadowUpdateDue =
                shadowDirty &&
                time - lastShadowUpdate >= 0.25f;

            if (shadowsEnabled &&
                (lightingChanged || shadowUpdateDue))
            {
                glActiveTexture(GL_TEXTURE1);

                glBindTexture(GL_TEXTURE_2D, 0);

                glActiveTexture(GL_TEXTURE0);

                shadowMap.begin();

                glEnable(GL_POLYGON_OFFSET_FILL);

                glPolygonOffset(1.5f, 2.0f);

                shadowSceneShader.use();

                shadowSceneShader.setMat4(
                    "uLightSpaceMatrix",
                    lightSpace
                );

                renderProcedural(
                    shadowSceneShader,
                    true
                );

                bucket.draw(
                    shadowSceneShader,
                    true
                );

                shadowModelShader.use();

                shadowModelShader.setMat4(
                    "uLightSpaceMatrix",
                    lightSpace
                );

                glUniform1i(
                    glGetUniformLocation(
                        shadowModelShader.ID,
                        "uTexture"
                    ),

                    0
                );

                renderModels(shadowModelShader);

                shadowModelShader.use();

                shadowModelShader.setBool(
                    "uAlphaMask",
                    false
                );

                helicopter.draw(
                    shadowModelShader,
                    helicopterRoot,
                    view,
                    false
                );

                glDisable(GL_POLYGON_OFFSET_FILL);

                shadowMap.end();

                cachedShadowPreset =
                    input.lightingPreset;

                shadowDirty = false;

                lastShadowUpdate = time;
            }


            // ==================================
            // CLEAR MAIN FRAMEBUFFER
            // ==================================

            glViewport(0, 0, width, height);

            glClearColor(
                lighting.skyColor.r,
                lighting.skyColor.g,
                lighting.skyColor.b,
                1.0f
            );

            glClear(
                GL_COLOR_BUFFER_BIT |
                GL_DEPTH_BUFFER_BIT
            );


            // ==================================
            // PASS 2: NEW PROCEDURAL SKY
            // ==================================

            sky.draw(
                view,

                projection,

                input.camera.Position,

                lighting.sunDirection,

                lighting.skyColor,

                wind,

                time,

                input.lightingPreset
            );


            // Bind environment textures.

            if (shadowMap.isReady())
                shadowMap.bind(1);

            burnMask.bind();


            // ==================================
            // PASS 3: TERRAIN AND LAKE
            // ==================================

            configureShader(
                sceneShader,
                input,
                projection,
                view,
                lightSpace,
                lighting,
                shadowsEnabled,
                lights,
                time
            );

            renderProcedural(sceneShader, false);


            // ==================================
            // PASS 4: LAKE INTERACTION
            // ==================================

            bucket.drawLakeEffects(
                sceneShader,

                time,

                flight.position,

                helicopter.getRPM(),

                Environment::WATER_LEVEL,

                [](float x, float z)
                {
                    return Environment::lakeDistance(
                        x, z
                    );
                }
            );


            // ==================================
            // PASS 5: GLTF FOREST MODELS
            // ==================================

            configureShader(
                modelShader,
                input,
                projection,
                view,
                lightSpace,
                lighting,
                shadowsEnabled,
                lights,
                time
            );

            renderModels(modelShader);


            // ==================================
            // PASS 6: PILOT AND BUCKET
            // ==================================

            sceneShader.use();

            pilot.draw(
                sceneShader,
                helicopterRoot,
                cockpitView
            );

            bucket.draw(sceneShader, false);


            // ==================================
            // PASS 7: HELICOPTER
            // ==================================

            configureShader(
                helicopterShader,
                input,
                projection,
                view,
                lightSpace,
                lighting,
                shadowsEnabled,
                lights,
                time
            );

            helicopter.draw(
                helicopterShader,
                helicopterRoot,
                view,
                true
            );


            // ==================================
            // PASS 8: FIRE AND EMBERS
            // ==================================

            if (input.fireEnabled)
            {
                fire.draw(
                    fireShader,
                    view,
                    projection,

                    input.camera.Position,
                    input.camera.Right,
                    input.camera.Up,

                    time
                );
            }


            // ==================================
            // PASS 9: SMOKE
            // ==================================

            smoke.draw(
                smokeShader,
                view,
                projection,

                input.camera.Right,
                input.camera.Up,

                lighting.skyColor,

                time
            );


            // ==================================
            // PASS 10: WATER AND STEAM
            // ==================================

            waterSystem.draw(
                view,
                projection,

                input.camera.Right,
                input.camera.Up,

                time
            );


            // ==================================
            // PASS 11: TWO CORNER HUD PANELS
            // ==================================

            if (input.hudVisible)
            {
                CornerHUD::Data d;

                d.engine = helicopter.isEngineRunning();

                d.rpm = helicopter.getRPM();

                d.altitude = helicopterAltitude(flight);

                d.speed = glm::length(glm::vec2(
                    flight.velocity.x,
                    flight.velocity.z));

                d.flightMode = input.helicopterMode;

                d.view = cameraModeName(input);

                d.healthy = stats.healthy;

                d.heating = stats.heating;

                d.burning = stats.burning;

                d.burnt = stats.burnt;

                d.extinguished = stats.extinguished;

                d.fireActive = input.fireEnabled;

                d.fast = input.fastSimulation;

                d.water = bucket.waterAmount();

                d.waterFraction = bucket.waterPercent();

                d.bucketStatus = collisionNotice > 0.0f
                    ? "OBSTACLE - ASCEND"
                    : bucket.status(overLake(
                        flight.position.x,
                        flight.position.z));

                hud.draw(width, height, d);
            }


            // ==================================
            // PRESENT FRAME
            // ==================================

            glfwSwapBuffers(window);
        }
    }
    catch (const std::exception& error)
    {
        std::cerr
            << "\nApplication error:\n"
            << error.what()
            << '\n';

        exitCode = -1;
    }

    glfwDestroyWindow(window);

    glfwTerminate();

    return exitCode;
}