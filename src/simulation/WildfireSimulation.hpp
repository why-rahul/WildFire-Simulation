#pragma once

#include <glm/glm.hpp>

#include <vector>
#include <algorithm>
#include <random>
#include <cmath>
#include <limits>
#include <cstddef>
#include <utility>


enum class TreeState
{
    Healthy = 0,
    Heating = 1,
    Burning = 2,
    Burnt = 3
};


class WildfireSimulation
{
public:

    // ==========================================
    // INDIVIDUAL TREE STATE
    // ==========================================

    struct Tree
    {
        glm::vec3 position{0.0f};

        TreeState state = TreeState::Healthy;

        float temperature = 0.0f;
        float moisture = 0.3f;
        float fuel = 1.0f;

        float wetness = 0.0f;
        float burnScar = 0.0f;

        bool wasExtinguished = false;


        float thermalFactor() const
        {
            return std::clamp(
                temperature *
                (1.0f - moisture * 0.65f),

                0.0f,
                1.0f
            );
        }


        float intensity() const
        {
            if (state != TreeState::Burning)
                return 0.0f;

            float fuelFactor =
                0.30f +
                0.70f * std::min(
                    1.0f,
                    fuel / 0.25f
                );

            return fuelFactor * thermalFactor();
        }
    };


    // ==========================================
    // SIMULATION STATISTICS
    // ==========================================

    struct Statistics
    {
        int healthy = 0;
        int heating = 0;
        int burning = 0;
        int burnt = 0;

        int wet = 0;
        int extinguished = 0;
    };


private:

    // ==========================================
    // BALANCED SIMULATION SETTINGS
    // ==========================================

    static constexpr float STEP = 0.1f;

    // Maximum distance between trees
    // for direct heat transfer.

    static constexpr float SPREAD_RADIUS = 6.5f;

    // Fixed base propagation strength.

    static constexpr float HEAT_TRANSFER = 0.18f;

    // Maximum accumulated incoming heat
    // per tree per simulation second.

    static constexpr float MAX_INCOMING_HEAT = 0.12f;

    // Natural cooling of non-burning trees.

    static constexpr float NATURAL_COOLING = 0.025f;

    // Fuel consumption per simulation second.

    static constexpr float BURN_RATE = 0.020f;

    // Slower evaporation after water application.

    static constexpr float WETNESS_DECAY = 0.012f;

    // Minimum wetness required to prevent ignition.

    static constexpr float WET_PROTECTION = 0.35f;

    // Water suppression coefficients.

    static constexpr float WATER_COOLING = 0.016f;

    static constexpr float WATER_ABSORPTION = 0.012f;

    static constexpr float WATER_WETTING = 0.020f;


    // ==========================================
    // NEIGHBOUR CONNECTIONS
    // ==========================================

    struct Neighbour
    {
        std::size_t index;

        float distance;

        glm::vec2 direction;

        float slope;
    };


    std::vector<Tree> trees;

    std::vector<std::vector<Neighbour>>
        neighbours;

    std::vector<float> incomingHeat;

    std::vector<float> nextTemperature;


    float accumulator = 0.0f;

    float simulationTime = 0.0f;

    float appliedWater = 0.0f;

    int extinguishingEvents = 0;


    // ==========================================
    // BUILD NEIGHBOUR CONNECTIONS
    // ==========================================

    void buildNeighbours()
    {
        neighbours.assign(
            trees.size(),
            {}
        );

        for (std::size_t i = 0;
             i < trees.size(); ++i)
        {
            for (std::size_t j = 0;
                 j < trees.size(); ++j)
            {
                if (i == j)
                    continue;

                glm::vec2 difference(
                    trees[j].position.x -
                        trees[i].position.x,

                    trees[j].position.z -
                        trees[i].position.z
                );

                float distance =
                    glm::length(difference);

                if (
                    distance < 0.001f ||

                    distance > SPREAD_RADIUS
                )
                {
                    continue;
                }

                float slope =
                    (
                        trees[j].position.y -
                        trees[i].position.y
                    ) / distance;

                neighbours[i].push_back({
                    j,

                    distance,

                    difference / distance,

                    slope
                });
            }
        }
    }


    // ==========================================
    // INITIAL IGNITION
    // ==========================================

    void igniteNearest(glm::vec2 target)
    {
        std::size_t best =
            trees.size();

        float bestDistance =
            std::numeric_limits<float>::max();


        for (std::size_t i = 0;
             i < trees.size(); ++i)
        {
            if (
                trees[i].state ==
                    TreeState::Burning ||

                trees[i].state ==
                    TreeState::Burnt
            )
            {
                continue;
            }

            glm::vec2 position(
                trees[i].position.x,
                trees[i].position.z
            );

            float distance =
                glm::length(position - target);

            if (distance < bestDistance)
            {
                bestDistance = distance;

                best = i;
            }
        }


        if (best < trees.size())
        {
            Tree& tree = trees[best];

            tree.state = TreeState::Burning;

            tree.temperature = 1.0f;

            tree.moisture = 0.0f;

            tree.burnScar = std::max(
                tree.burnScar,

                0.45f
            );
        }
    }


    // ==========================================
    // PERSISTENT BURN DAMAGE
    // ==========================================

    static void recordDamage(Tree& tree)
    {
        float damage =
            0.45f +
            (1.0f - tree.fuel) * 0.55f;

        tree.burnScar = std::max(
            tree.burnScar,

            damage
        );
    }


    // ==========================================
    // EXTINGUISH FIRE
    // ==========================================

    void extinguish(Tree& tree)
    {
        if (tree.state != TreeState::Burning)
            return;

        recordDamage(tree);

        tree.state =
            tree.temperature >= 0.12f

                ? TreeState::Heating

                : TreeState::Healthy;

        tree.wasExtinguished = true;

        ++extinguishingEvents;
    }


    // ==========================================
    // FIXED SIMULATION STEP
    // ==========================================

    bool simulateStep(glm::vec3 wind)
    {
        bool changed = false;


        // --------------------------------------
        // WIND DIRECTION
        // --------------------------------------

        glm::vec2 windXZ(
            wind.x,
            wind.z
        );

        float speed =
            glm::length(windXZ);

        glm::vec2 direction(0.0f);

        if (speed > 0.001f)
        {
            direction =
                windXZ / speed;
        }


        // Limit wind influence on propagation.
        // Strong wind still affects the visual
        // smoke and particles independently.

        float limitedWind =
            std::min(speed, 2.0f);


        // --------------------------------------
        // PREPARE SIMULATION BUFFERS
        // --------------------------------------

        incomingHeat.assign(
            trees.size(),

            0.0f
        );

        nextTemperature.resize(
            trees.size()
        );


        // --------------------------------------
        // NATURAL COOLING AND EVAPORATION
        // --------------------------------------

        for (std::size_t i = 0;
             i < trees.size(); ++i)
        {
            Tree& tree = trees[i];


            // Water evaporates gradually.

            float evaporation =
                WETNESS_DECAY *
                (1.0f + tree.temperature);

            tree.wetness = std::max(
                0.0f,

                tree.wetness -
                    STEP * evaporation
            );

            nextTemperature[i] =
                tree.temperature;


            // Non-burning trees naturally cool.

            if (
                tree.state == TreeState::Healthy ||

                tree.state == TreeState::Heating
            )
            {
                float cooling =
                    NATURAL_COOLING +

                    tree.wetness * 0.18f;

                nextTemperature[i] =
                    std::max(
                        0.0f,

                        tree.temperature -
                            STEP * cooling
                    );
            }
        }


        // --------------------------------------
        // BALANCED HEAT TRANSFER
        // --------------------------------------

        for (std::size_t i = 0;
             i < trees.size(); ++i)
        {
            const Tree& source = trees[i];

            if (source.state != TreeState::Burning)
                continue;


            float sourceIntensity =
                source.intensity();


            if (sourceIntensity <= 0.0001f)
                continue;


            for (const Neighbour& n : neighbours[i])
            {
                const Tree& target =
                    trees[n.index];


                // Do not transfer ignition heat
                // to already burning or dead trees.

                if (
                    target.state ==
                        TreeState::Burning ||

                    target.state ==
                        TreeState::Burnt
                )
                {
                    continue;
                }


                // --------------------------------
                // DISTANCE ATTENUATION
                // --------------------------------

                float distanceFactor =
                    1.0f /
                    (
                        1.0f +

                        0.035f *
                        n.distance *
                        n.distance
                    );


                // --------------------------------
                // MODERATE WIND INFLUENCE
                // --------------------------------

                float alignment =
                    glm::dot(
                        direction,

                        n.direction
                    );

                float windFactor =
                    std::clamp(
                        1.0f +

                        alignment *
                        limitedWind *
                        0.12f,

                        0.75f,

                        1.25f
                    );


                // --------------------------------
                // MODERATE SLOPE INFLUENCE
                // --------------------------------

                float slopeFactor =
                    std::clamp(
                        1.0f +
                        n.slope * 0.50f,

                        0.85f,

                        1.15f
                    );


                // --------------------------------
                // WET VEGETATION PROTECTION
                // --------------------------------

                float wetProtection =
                    std::max(
                        0.05f,

                        1.0f -
                            0.95f *
                            target.wetness
                    );


                // --------------------------------
                // FIXED BASE HEAT TRANSFER
                // --------------------------------

                float heat =
                    HEAT_TRANSFER *

                    sourceIntensity *

                    distanceFactor *

                    windFactor *

                    slopeFactor *

                    wetProtection;


                incomingHeat[n.index] +=
                    heat;
            }
        }


        // --------------------------------------
        // PREVENT CHAIN-REACTION ACCELERATION
        // --------------------------------------

        for (std::size_t i = 0;
             i < trees.size(); ++i)
        {
            float limitedHeat =
                std::clamp(
                    incomingHeat[i],

                    0.0f,

                    MAX_INCOMING_HEAT
                );

            nextTemperature[i] +=
                limitedHeat * STEP;
        }


        // --------------------------------------
        // UPDATE INDIVIDUAL TREES
        // --------------------------------------

        for (std::size_t i = 0;
             i < trees.size(); ++i)
        {
            Tree& tree = trees[i];

            TreeState previousState =
                tree.state;


            // ==================================
            // HEALTHY AND HEATING TREES
            // ==================================

            if (
                tree.state == TreeState::Healthy ||

                tree.state == TreeState::Heating
            )
            {
                tree.temperature =
                    std::clamp(
                        nextTemperature[i],

                        0.0f,

                        1.5f
                    );


                // Hot vegetation gradually dries.

                if (tree.temperature > 0.20f)
                {
                    float drying =
                        tree.temperature *

                        0.035f *

                        (1.0f -
                         tree.wetness * 0.75f);

                    tree.moisture =
                        std::max(
                            0.0f,

                            tree.moisture -
                                drying * STEP
                        );
                }


                // Moist trees require more heat
                // before they can ignite.

                float ignitionThreshold =
                    0.70f +

                    tree.moisture * 0.65f;


                // Additional protection from
                // recently applied water.

                ignitionThreshold +=
                    tree.wetness * 0.30f;


                // Ignite only after sufficient
                // temperature accumulation.

                if (
                    tree.temperature >=
                        ignitionThreshold &&

                    tree.wetness <
                        WET_PROTECTION &&

                    tree.fuel > 0.0f
                )
                {
                    tree.state =
                        TreeState::Burning;

                    tree.temperature = 1.0f;

                    tree.moisture = 0.0f;

                    recordDamage(tree);
                }

                else if (
                    tree.temperature >= 0.20f
                )
                {
                    tree.state =
                        TreeState::Heating;
                }

                else if (
                    tree.temperature < 0.12f
                )
                {
                    tree.state =
                        TreeState::Healthy;
                }
            }


            // ==================================
            // BURNING TREES
            // ==================================

            else if (
                tree.state == TreeState::Burning
            )
            {
                // Burning vegetation dries.

                tree.moisture = std::max(
                    0.0f,

                    tree.moisture -
                        STEP * 0.10f
                );


                // Fire can recover gradually
                // if insufficient water is applied.

                float recovery =
                    0.18f *

                    (1.0f - tree.temperature);


                float waterCooling =
                    0.25f * tree.wetness;


                tree.temperature =
                    std::clamp(
                        tree.temperature +

                        STEP *
                        (
                            recovery -
                            waterCooling
                        ),

                        0.0f,

                        1.0f
                    );


                // Extinguish sufficiently cooled fire.

                if (tree.temperature <= 0.20f)
                {
                    extinguish(tree);
                }

                else
                {
                    // Fixed fuel consumption rate.
                    // Independent of visual fire size.

                    float burnRate =
                        BURN_RATE *

                        tree.thermalFactor();


                    tree.fuel = std::max(
                        0.0f,

                        tree.fuel -
                            burnRate * STEP
                    );

                    recordDamage(tree);


                    // Completely consumed tree.

                    if (tree.fuel <= 0.0f)
                    {
                        tree.state =
                            TreeState::Burnt;

                        tree.temperature = 0.0f;

                        tree.burnScar = 1.0f;
                    }
                }
            }


            if (previousState != tree.state)
            {
                changed = true;
            }
        }


        simulationTime += STEP;

        return changed;
    }


public:

    // ==========================================
    // INITIALIZE FOREST
    // ==========================================

    void initialize(
        const std::vector<glm::vec3>& positions)
    {
        trees.clear();

        trees.reserve(
            positions.size()
        );

        for (const glm::vec3& position : positions)
        {
            Tree tree;

            tree.position = position;

            trees.push_back(tree);
        }

        buildNeighbours();

        reset();
    }


    // ==========================================
    // RESET WILDFIRE
    // ==========================================

    void reset()
    {
        std::mt19937 rng(902);

        std::uniform_real_distribution<float>
            moistureDistribution(
                0.15f,

                0.60f
            );


        for (Tree& tree : trees)
        {
            tree.state =
                TreeState::Healthy;

            tree.temperature = 0.0f;

            tree.fuel = 1.0f;

            tree.moisture =
                moistureDistribution(rng);

            tree.wetness = 0.0f;

            tree.burnScar = 0.0f;

            tree.wasExtinguished = false;
        }


        simulationTime = 0.0f;

        accumulator = 0.0f;

        appliedWater = 0.0f;

        extinguishingEvents = 0;


        incomingHeat.assign(
            trees.size(),

            0.0f
        );

        nextTemperature.assign(
            trees.size(),

            0.0f
        );


        // Preserve the original ignition locations.

        igniteNearest({
            14.0f, -18.0f
        });

        igniteNearest({
            19.0f, -18.0f
        });

        igniteNearest({
            24.0f, -23.0f
        });

        igniteNearest({
            19.0f, -28.0f
        });
    }


    // ==========================================
    // APPLY WATER TO INDIVIDUAL TREE
    // ==========================================

    bool applyWater(
        std::size_t index,

        float litres)
    {
        if (
            index >= trees.size() ||

            litres <= 0.0f
        )
        {
            return false;
        }


        Tree& tree = trees[index];


        // Completely burnt trees cannot recover.

        if (tree.state == TreeState::Burnt)
            return false;


        bool wasHot =
            tree.state == TreeState::Burning ||

            tree.temperature >= 0.35f;


        appliedWater += litres;


        if (tree.state == TreeState::Burning)
        {
            recordDamage(tree);
        }


        // Reduce temperature.

        tree.temperature = std::max(
            0.0f,

            tree.temperature -
                litres * WATER_COOLING
        );


        // Increase internal moisture.

        tree.moisture = std::min(
            1.0f,

            tree.moisture +
                litres * WATER_ABSORPTION
        );


        // Increase temporary surface wetness.

        tree.wetness = std::min(
            1.0f,

            tree.wetness +
                litres * WATER_WETTING
        );


        // Check successful extinguishing.

        if (
            tree.state == TreeState::Burning &&

            tree.temperature <= 0.20f
        )
        {
            extinguish(tree);
        }

        else if (
            tree.state == TreeState::Heating &&

            tree.temperature < 0.12f
        )
        {
            tree.state =
                TreeState::Healthy;
        }


        // Generate steam only if the
        // contacted vegetation was hot.

        return wasHot;
    }


    // ==========================================
    // APPLY WATER AROUND IMPACT LOCATION
    // ==========================================

    bool applyWaterAt(
        glm::vec3 position,

        float litres,

        float radius = 2.8f)
    {
        if (
            litres <= 0.0f ||

            radius <= 0.0f
        )
        {
            return false;
        }


        std::vector<
            std::pair<std::size_t, float>
        > targets;


        float totalWeight = 0.0f;


        for (std::size_t i = 0;
             i < trees.size(); ++i)
        {
            const Tree& tree = trees[i];


            if (tree.state == TreeState::Burnt)
                continue;


            glm::vec2 difference(
                position.x -
                    tree.position.x,

                position.z -
                    tree.position.z
            );


            float distance =
                glm::length(difference);


            if (distance >= radius)
                continue;


            float weight =
                1.0f -
                distance / radius;


            targets.push_back({
                i,

                weight
            });


            totalWeight += weight;
        }


        if (totalWeight <= 0.0f)
            return false;


        bool hotSurface = false;


        // Distribute the actual water volume
        // among nearby trees.

        for (const auto& target : targets)
        {
            float portion =
                litres *

                target.second /

                totalWeight;


            if (applyWater(
                    target.first,

                    portion
                ))
            {
                hotSurface = true;
            }
        }


        return hotSurface;
    }


    // ==========================================
    // MAIN SIMULATION UPDATE
    // ==========================================

    bool update(
        float deltaTime,

        glm::vec3 wind,

        float visualFireStrength)
    {
        // Preserve compatibility with main.cpp.
        //
        // Visual fire strength no longer
        // controls wildfire propagation.

        (void)visualFireStrength;


        accumulator += std::clamp(
            deltaTime,

            0.0f,

            0.25f
        );


        bool changed = false;


        // Fixed timestep simulation.
        // Independent of rendering frame rate.

        while (accumulator >= STEP)
        {
            if (simulateStep(wind))
            {
                changed = true;
            }

            accumulator -= STEP;
        }


        return changed;
    }


    // ==========================================
    // PUBLIC DATA ACCESS
    // ==========================================

    const std::vector<Tree>& getTrees() const
    {
        return trees;
    }


    float getTime() const
    {
        return simulationTime;
    }


    float getAppliedWater() const
    {
        return appliedWater;
    }


    int getExtinguishingEvents() const
    {
        return extinguishingEvents;
    }


    // ==========================================
    // COLLECT STATISTICS
    // ==========================================

    Statistics getStatistics() const
    {
        Statistics result;


        for (const Tree& tree : trees)
        {
            switch (tree.state)
            {
                case TreeState::Healthy:

                    ++result.healthy;

                    break;


                case TreeState::Heating:

                    ++result.heating;

                    break;


                case TreeState::Burning:

                    ++result.burning;

                    break;


                case TreeState::Burnt:

                    ++result.burnt;

                    break;
            }


            if (
                tree.wetness > 0.05f &&

                tree.state != TreeState::Burnt
            )
            {
                ++result.wet;
            }


            if (
                tree.wasExtinguished &&

                (
                    tree.state == TreeState::Healthy ||

                    tree.state == TreeState::Heating
                )
            )
            {
                ++result.extinguished;
            }
        }


        return result;
    }
};