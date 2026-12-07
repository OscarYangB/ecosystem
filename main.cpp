#include <opencv2/core.hpp>
#include <opencv2/videoio.hpp>
#include <opencv2/highgui.hpp>
#include <opencv2/objdetect/aruco_detector.hpp>
#include "platform_render.h"
#include <iostream>
#include <box2d/box2d.h>
#include "ant.h"
#include "physics.h"
#include <SDL3/SDL.h>
#include <SDL3/SDL_mutex.h>
#include "opencv2/geometry.hpp"

static constexpr char* WINDOW = "window";

b2Vec2 random_direction() {
    return b2RotateVector(b2MakeRot(random_float(0.f, 2.f * 3.14f)), b2Vec2{ 1.f, 0.f });
}

enum class AnimationType {
    PING_PONG,
    HIT_AND_RUN,
    BACKWARD,
    FORWARD,
};

struct Animation {
    std::vector<SDL_Texture*> textures = {};
    int index = 0;
    bool forward = true;
    float framerate = 6.f;
    float timer = 0;
    AnimationType type = AnimationType::PING_PONG;
    SDL_Texture* eating_texture = nullptr;
    float eating_timer = 0.f;

    inline SDL_Texture* get_texture() {
        if (eating_timer > 0.f && eating_texture != nullptr) {
            return eating_texture;
        }
        return textures[index];
    }

    inline void update(float deltatime) {
        if (eating_timer > 0.f) {
            eating_timer -= deltatime;
        }

        if (type == AnimationType::FORWARD || type == AnimationType::HIT_AND_RUN) {
            forward = true;
        }
        else if (type == AnimationType::BACKWARD) {
            forward = false;
        }

        timer += deltatime;
        if (timer > 1.f / framerate) {
            timer = 0.f;
            if (forward) {
                index++;
                if (index > textures.size() - 1) {
                    if (type == AnimationType::PING_PONG) {
                        forward = false;
                        index = textures.size() - 2;
                    }
                    else if (type == AnimationType::FORWARD) {
                        index = 0;
                    }
                    else {
                        index -= 5;
                    }
                }
            }
            else {
                index--;
                if (index < 0) {
                    if (type == AnimationType::PING_PONG) {
                        forward = true;
                        index = 2;
                    }
                    else {
                        index = textures.size() - 1;
                    }
                }
            }
        }
    }
};

b2Vec2 tree_positions[] = {
    { 400.f, 400.f },
    { 500.f, 440.f },
    { 660.f, 420.f },
    { 720.f, 430.f },
    { 800.f, 460.f },

    { 1000.f, 1000.f },
    { 1200.f, 900.f },

    { 1500.f, 200.f },
    { 1400.f, 100.f },
};

enum class Species {
    Deer,
    Frog,
    Spider,
    Bird,
};

enum class MonumentType {
    SPAWNER,
    ATTRACTOR,
    REPELLOR,
    TSTS,
    SWARM,
    KILL_SPECIES,
    SPEEDUP,
    GROWTH
};

struct Monument {
    MonumentType type;
    Species species;
    float value;

    b2Vec2 position{};
    float angle{};
    int frames_last_seen{};
    Animation animation{};
};

constexpr size_t NUMBER_OF_MONUMENTS = 36;

Monument monuments[]{
    { MonumentType::SPAWNER, Species::Spider, 1.f },
    { MonumentType::SPAWNER, Species::Deer, 1.f },
    { MonumentType::SPAWNER, Species::Frog, 1.f },

    { MonumentType::SPAWNER, Species::Spider, 2.f },
    { MonumentType::SPAWNER, Species::Deer, 2.f },
    { MonumentType::SPAWNER, Species::Frog, 2.f },

    { MonumentType::SPEEDUP, Species::Spider, 0.25f },
    { MonumentType::SPEEDUP, Species::Spider, 10.f },

    { MonumentType::SPAWNER, Species::Spider, 3.f },
    { MonumentType::SPAWNER, Species::Deer, 3.f },
    { MonumentType::SPAWNER, Species::Frog, 3.f },

    { MonumentType::TSTS, Species::Spider, 10.f },

    { MonumentType::ATTRACTOR, Species::Spider, 1.f },
    { MonumentType::ATTRACTOR, Species::Deer, 1.f },
    { MonumentType::ATTRACTOR, Species::Frog, 1.f },

    { MonumentType::ATTRACTOR, Species::Spider, 2.f },
    { MonumentType::ATTRACTOR, Species::Deer, 2.f },
    { MonumentType::ATTRACTOR, Species::Frog, 2.f },

    { MonumentType::REPELLOR, Species::Spider, 2.f },
    { MonumentType::REPELLOR, Species::Deer, 2.f },
    { MonumentType::REPELLOR, Species::Frog, 2.f },

    { MonumentType::SWARM, Species::Bird, 1.f },
    { MonumentType::SWARM, Species::Bird, 2.f },
    { MonumentType::SWARM, Species::Bird, 3.f },
    { MonumentType::SWARM, Species::Bird, 4.f },

    { MonumentType::KILL_SPECIES, Species::Spider, 1.f },
    { MonumentType::KILL_SPECIES, Species::Deer, 1.f },
    { MonumentType::KILL_SPECIES, Species::Frog, 1.f },

    { MonumentType::KILL_SPECIES, Species::Spider, 2.f },
    { MonumentType::KILL_SPECIES, Species::Deer, 2.f },
    { MonumentType::KILL_SPECIES, Species::Frog, 2.f },

    { MonumentType::KILL_SPECIES, Species::Spider, 3.f },
    { MonumentType::KILL_SPECIES, Species::Deer, 3.f },
    { MonumentType::KILL_SPECIES, Species::Frog, 3.f },

    { MonumentType::GROWTH, Species::Spider, 4.f },
    { MonumentType::GROWTH, Species::Spider, 10.f },
};

cv::VideoCapture video;
cv::Mat frame;
cv::Mat cropped_frame;
cv::aruco::DetectorParameters detectorParams = cv::aruco::DetectorParameters();
cv::aruco::Dictionary dictionary = cv::aruco::getPredefinedDictionary(cv::aruco::DICT_4X4_50);
cv::aruco::ArucoDetector detector;

struct DetectedStructure {
    b2Vec2 position;
    float angle;
    int id;
};

std::vector<DetectedStructure> detected_structures{};
bool detected_strucutures_dirty = false;
SDL_Mutex* mutex = nullptr;

cv::Mat perspective_matrix;
bool apply_perspective = false;

void test() {
    video = cv::VideoCapture(0, cv::CAP_DSHOW);
    video.set(cv::CAP_PROP_FRAME_WIDTH, 1280);
    video.set(cv::CAP_PROP_FRAME_HEIGHT, 720);

    if (!video.isOpened())
    {
        std::cout << "Could not open video.";
    }
    //detectorParams.minMarkerPerimeterRate = 0.003;
    //detectorParams.minOtsuStdDev = 1.f;
    detector = cv::aruco::ArucoDetector(dictionary, detectorParams);

    static constexpr char* WINDOW = "window";
    cv::namedWindow(WINDOW, cv::WINDOW_AUTOSIZE);

    while (true) {
        video >> frame;

        std::vector<int> markerIds;
        std::vector<std::vector<cv::Point2f>> markerCorners, rejectedCandidates;
        detector.detectMarkers(frame, markerCorners, markerIds, rejectedCandidates);
        cv::aruco::drawDetectedMarkers(frame, markerCorners, markerIds);

        cv::imshow(WINDOW, frame);
        char c = (char)cv::waitKey(16);
    }
}

static int SDLCALL computer_vision_thread(void* ptr) {
    while (true) {
        video >> frame;
        std::vector<int> markerIds;
        std::vector<std::vector<cv::Point2f>> markerCorners, rejectedCandidates;
        detector.detectMarkers(frame, markerCorners, markerIds, rejectedCandidates);

        SDL_LockMutex(mutex);
        detected_structures.clear();
        for (int i = 0; i < markerIds.size(); i++) {
            cv::Point2f center = (markerCorners[i][0] + markerCorners[i][1] + markerCorners[i][2] + markerCorners[i][3]) / 4.f;
            cv::Point2f top_left = markerCorners[i][0];
            cv::Point2f top_right = markerCorners[i][1];

            if (apply_perspective) {
                std::array<cv::Point2f, 3> output = { center, top_left, top_right };
                cv::perspectiveTransform(std::array<cv::Point2f, 3>{center, top_left, top_right}, output, perspective_matrix);
                center = output[0];
                if (center.x < 0.f || center.x > 1.f || center.y < 0.f || center.y > 1.f) {
                    continue;
                }
                center.x *= get_screen_width();
                center.y *= get_screen_height();
                top_left = output[1];
                top_right = output[1];
            }
            else {
                center.x = (center.x / frame.cols) * get_screen_width();
                center.y = (center.y / frame.rows) * get_screen_height();
            }

            b2Vec2 direction = b2Normalize(b2Vec2{top_right.x - top_left.x, top_right.y - top_left.y });
            float angle = std::atan2(direction.y, direction.x);
            detected_structures.emplace_back(DetectedStructure{b2Vec2{ center.x, center.y }, angle, markerIds[i]});
        }
        detected_strucutures_dirty = true;
        SDL_UnlockMutex(mutex);

    }
}

struct Ant {
    float start_lifespan;
    float lifespan;
    float health;
    float speed;
    float cooldown_timer = 0.f;
    b2BodyId body_id;
    b2Vec2 intended_direction = { 1.f, 1.f };
    b2Vec2 velocity = { 1.f, 1.f };
    float direction_timer = 0.f;
    bool dead = false;
    Animation animation{};
    Species species;
    float w;
    float h;
    float scale;
    float r;
    float g;
    float b;
    float reproduce_chance = 0.5f;
    bool is_tsts = false;

    inline void heal(float amount) {
        health += amount;
        health = std::min(health, 180.f);
    }

    inline void init(float x, float y, Species species) {
        this->species = species;
        body_id = create_physics_entity(x, y, 20.f, species == Species::Bird);
        start_lifespan = random_float(180.f, 360.f);
        lifespan = start_lifespan;
        health = random_float(60.f, 180.f);
        speed = random_float(8.f, 12.f) * 4.f;
        scale = random_float(0.9f, 1.1f);
        r = random_float(0.9f, 1.0f);
        g = random_float(0.9f, 1.0f);
        b = random_float(0.9f, 1.0f);
        intended_direction = random_direction();
        velocity = intended_direction;
        b2Body_SetLinearVelocity(body_id, velocity);

        if (species == Species::Spider) {
            reproduce_chance = 0.8f;
            w = 50.f;
            h = 50.f;
            if (is_tsts) {
                animation.textures = { tsts_1, tsts_2, tsts_3, tsts_4 };
                reproduce_chance = 0.f;
                w = 120.f;
                h = 211.f;
                health = 20.f;
            }
            else {
                float random = random_float(0.f, 1.f);
                if (random < 0.3f) {
                    animation.textures = { spider_1, spider_2, spider_3 };
                }
                else if (random < 0.6f) {
                    animation.textures = { red_spider_1, red_spider_2, red_spider_3 };
                }
                else {
                    animation.textures = { yellow_spider_1, yellow_spider_2, yellow_spider_3 };
                }
            }

        }
        else if (species == Species::Deer) {
            float random = random_float(0.f, 1.f);
            if (random < 0.3f) {
              animation.textures = { deer_1, deer_2, deer_3, deer_4 };
              animation.eating_texture = deer_eating;
            }
            else if (random < 0.6f) {
                animation.textures = { blue_deer_1, blue_deer_2, blue_deer_3, blue_deer_4 };
                animation.eating_texture = blue_deer_eating;
            }
            else {
                animation.textures = { purple_deer_1, purple_deer_2, purple_deer_3, purple_deer_4 };
                animation.eating_texture = purple_deer_eating;
            }
            w = 50.f * 1.4f;
            h = 100.f * 1.4f;
            speed /= 2.f;
            health *= 1.5f;
            reproduce_chance = 0.2f;
        }
        else if (species == Species::Frog) {
            float random = random_float(0.f, 1.f);
            if (random < 0.3f) {
                animation.textures = { frog_1, frog_2, frog_3, frog_4 };
                animation.eating_texture = frog_eating;
            }
            else if (random < 0.6f) {
                animation.textures = { green_frog_1, green_frog_2, green_frog_3,green_frog_4 };
                animation.eating_texture = green_frog_eating;
            }
            else {
                animation.textures = { sick_frog_1, sick_frog_2, sick_frog_3,sick_frog_4 };
                animation.eating_texture = sick_frog_eating;
            }
            w = 64.f;
            h = 100.f;
            speed *= 0.7f;
            reproduce_chance = 0.30f;
            animation.framerate = 10.f;
        }
        else if (species == Species::Bird) {
            if (random_float(0.f, 1.f) > 0.5f) {
                animation.textures = { bird_blue_1, bird_blue_2, bird_blue_3 };
            }
            else {
                animation.textures = { bird_orange_1, bird_orange_2, bird_orange_3 };
            }
            w = 83.f;
            h = 108.f;
            speed *= 4.f;
            animation.framerate = 30.f;
        }
    }

    inline void destroy() {
        destroy_physics_entity(body_id);
    }
};


struct Food {
    b2Vec2 position;
    float r;
    float g;
    float b;
    int type;
    float rotation;
};

struct Tree {
    static constexpr float TREE_MARGIN = 150.f;
    static constexpr float TREE_SIZE = 250.f;
    static constexpr int HEALTH_MORE_THAN_FRUIT = 6;
    Animation animation{};
    b2BodyId body_id;
    float scale;
    bool dead = false;
    float grow_timer;
    float death_timer;
    float r;
    float g;
    float b;
    std::vector<Food> food = {};
    int health;

    inline void reset_grow_timer(size_t number_of_trees) {
        grow_timer = random_float(25.f, 60.f);
    }

    inline void add_food() {
        if (food.size() > 10) return;
        b2Vec2 position = b2Body_GetPosition(body_id);
        health++;
        float variance = TREE_SIZE / 4.f;
        Food new_food = { b2Vec2{ random_float(position.x - variance, position.x + variance), random_float(position.y - variance, position.y + variance) },
            random_float(0.9f, 1.f), random_float(0.9f, 1.f), random_float(0.9f, 1.f), random_integer(0, 10), random_float(0.f, 2.f * 3.14) };
        food.emplace_back(new_food);
    }

    inline void init(float x, float y, bool has_fruit) {
        scale = random_float(0.4f, 1.2f);
        body_id = create_static_physics_entity(x, y, random_float(0.f, 360.f), (TREE_SIZE * scale) / 2.f);
        animation.textures = { tree_1, tree_2, tree_3 };
        animation.framerate = random_float(4.f, 8.f) / 4.f;
        reset_grow_timer(0);
        death_timer = random_float(60.f, 140.f);
        r = random_float(0.4f, 1.f);
        g = random_float(0.9f, 1.f);
        b = random_float(0.6f, 1.f);
        
        if (has_fruit) {
            int fruit = random_integer(4, 8);
            health = fruit + HEALTH_MORE_THAN_FRUIT;
            death_timer = 160.f;
            for (int i = 0; i < fruit; i++) {
                add_food();
            }
        }
        else {
            health = 20;
        }

        b2Body_SetUserData(body_id, this);
    }

    inline void destroy() {
        destroy_physics_entity(body_id);
    }
};

std::vector<Tree> trees = {};
std::vector<Ant> ants = {};

b2Vec2 get_closest_tree_position(b2Vec2 position, const Tree* ignore) {
    float smallest_distance = 500000.f;
    b2Vec2 closest_tree = b2Vec2_zero;
    for (Tree& tree : trees) {
        if (&tree == ignore) {
            continue;
        }
        b2Vec2 tree_position = b2Body_GetPosition(tree.body_id);
        float distance = b2Distance(tree_position, position);
        if (distance < smallest_distance) {
            smallest_distance = distance;
            closest_tree = tree_position;
        }
    }
    return closest_tree;
}

b2Vec2 get_closest_ant_position(b2Vec2 position, Ant* ignore, Species species) {
    float smallest_distance = 500000.f;
    b2Vec2 closest_ant = b2Vec2_zero;
    for (Ant& ant : ants) {
        if (&ant == ignore || ant.species != species) {
            continue;
        }
        b2Vec2 ant_position = b2Body_GetPosition(ant.body_id);
        float distance = b2Distance(ant_position, position);
        if (distance < smallest_distance) {
            smallest_distance = distance;
            closest_ant = ant_position;
        }
    }
    return closest_ant;
}

void calibrate() {
    draw_white();
    start_render();
    const float code_size = 500.f;
    const float margin = 14.f;
    const int screen_width = get_screen_width() - margin;
    const int screen_height = get_screen_height() - margin;
    render_code(margin, margin, code_size, code_size, code_1);
    render_code(screen_width - code_size, margin, code_size, code_size, code_2);
    render_code(margin, screen_height - code_size, code_size, code_size, code_3);
    render_code(screen_width - code_size, screen_height - code_size, code_size, code_size, code_4);
    end_render();
    draw_black();

    SDL_Delay(5000.f);

    cv::Point2f top_left = { -1.f, -1.f };
    cv::Point2f top_right = { -1.f, -1.f };
    cv::Point2f bottom_left = { -1.f, -1.f };
    cv::Point2f bottom_right = { -1.f, -1.f };
    bool found[4] = {false, false, false, false};

    for (int i = 0; i < 16; i++) {
        video >> frame;
        char c = (char)cv::waitKey(16);
    }

    std::vector<int> markerIds;
    std::vector<std::vector<cv::Point2f>> markerCorners, rejectedCandidates;
    detector.detectMarkers(frame, markerCorners, markerIds, rejectedCandidates);
    for (int i = 0; i < markerIds.size(); i++) {
        if (markerIds[i] == 40) {
            top_left = markerCorners[i][0];
            std::cout << "Found top left" << "\n";
            found[0] = true;
        }
        else if (markerIds[i] == 41) {
            top_right = markerCorners[i][1];
            std::cout << "Found top right" << "\n";
            found[1] = true;
        }
        else if (markerIds[i] == 42) {
            std::cout << "Found bottom_left" << "\n";
            bottom_left = markerCorners[i][3];
            found[2] = true;
        }
        else if (markerIds[i] == 43) {
            std::cout << "Found bottom right" << "\n";
            bottom_right = markerCorners[i][2];
            found[3] = true;
        }
    }

    for (int i = 0; i < 4; i++) {
        if (!found[i]) {
            apply_perspective = false;
            return;
        }
    }

    apply_perspective = true;
    cv::Point2f corners[4] = { top_left, top_right, bottom_left, bottom_right };
    cv::Point2f unit_square[4] = { { 0.f,0.f },{1.f, 0.f},{0.f, 1.f},{1.f, 1.f} };
    perspective_matrix = cv::getPerspectiveTransform(corners, unit_square);
    std::cout << "Done calibrating." << "\n";
}

enum class AttractorType {
    ATTRACT,
    REPEL,
    KILL
};

struct Attractor {
    AttractorType type;
    b2Vec2 position;
    float power;
    Species species;
};
std::vector<Attractor> attractors{};

struct Speedup {
    float amount;
    b2Vec2 position;
    float radius;
    bool for_trees;
};
std::vector<Speedup> speedups{};

float get_local_speedup(b2Vec2 position, bool trees) {
    float speed = 1.f;
    for (const Speedup& speedup : speedups) {
        if (speedup.for_trees != trees) {
            continue;
        }
        if (b2Distance(position, speedup.position) < speedup.radius) {
            speed *= speedup.amount;
        }
    }
    return speed;
}

void attract_ant(Ant& ant) {
    for (const Attractor& attractor : attractors) {
        if (attractor.species != ant.species && attractor.type != AttractorType::REPEL) continue;
        b2Vec2 me_to_attractor = attractor.position - b2Body_GetPosition(ant.body_id);
        if (b2Length(me_to_attractor) < attractor.power) {
            if (attractor.type == AttractorType::REPEL) me_to_attractor *= -1.f;
            ant.intended_direction = b2Normalize(me_to_attractor);
        }
        if (attractor.type == AttractorType::KILL && b2Length(me_to_attractor) < MONUMENT_LENGTH) {
            ant.dead = true;
        }
    }
}

b2Vec2 random_position_on_edge() {
    constexpr float margin = 50.f;
    b2Vec2 random_position{};
    int random_number = random_integer(1, 4);
    if (random_number == 1) {
        random_position = { margin, random_float(margin, get_screen_height() - margin) };
    }
    else if (random_number == 2) {
        random_position = { get_screen_width() - margin, random_float(margin, get_screen_height() - margin) };
    }
    else if (random_number == 3) {
        random_position = { random_float(margin, get_screen_width() - margin), margin };
    }
    else if (random_number == 4) {
        random_position = { random_float(margin, get_screen_width() - margin), get_screen_height() - margin };
    }
    return random_position;
}

void spawn_bird(b2Vec2 position, b2Vec2 new_velocity) {
    ants.emplace_back();
    ants[ants.size() - 1].init(position.x, position.y, Species::Bird);
    ants[ants.size() - 1].velocity = new_velocity;
    b2Body_SetLinearVelocity(ants[ants.size() - 1].body_id, ants[ants.size() - 1].velocity * ants[ants.size() - 1].speed);
}

int main() {
    //test();
    
    //for (int i = 40; i < 44; i++) {
    //    cv::Mat markerImage;
    //    cv::aruco::Dictionary dictionary = cv::aruco::getPredefinedDictionary(cv::aruco::DICT_4X4_50);
    //    cv::aruco::generateImageMarker(dictionary, i, 400, markerImage, 1);
    //    cv::imwrite("marker" + std::to_string(i) + ".png", markerImage);
    //}
    //return 0;

    video = cv::VideoCapture(0, cv::CAP_DSHOW);
    video.set(cv::CAP_PROP_FRAME_WIDTH, 1280);
    video.set(cv::CAP_PROP_FRAME_HEIGHT, 720);

    if (!video.isOpened())
    {
        std::cout << "Could not open video.";
        return -1;
    }
    //detectorParams.minMarkerPerimeterRate = 0.003;
    //detectorParams.minOtsuStdDev = 1.f;
    detector = cv::aruco::ArucoDetector(dictionary, detectorParams);
    start_window();
    while (!apply_perspective) {
        calibrate();
    }
    start_render();
    end_render();
    SDL_Delay(2000.f);

    mutex = SDL_CreateMutex();

    SDL_CreateThread(computer_vision_thread, "TestThread", (void*)NULL);

    for (Monument& monument : monuments) {
        monument.animation.framerate = 6.f;
        if (monument.type == MonumentType::SPAWNER || monument.type == MonumentType::SWARM || monument.type == MonumentType::TSTS) {
            for (int i = 0; i < 10; i++) {
                monument.animation.textures.emplace_back(ripples_1[i]);
            }
        }
        else if (monument.type == MonumentType::ATTRACTOR || monument.type == MonumentType::KILL_SPECIES) {
            monument.animation.type = AnimationType::BACKWARD;
            for (int i = 0; i < ripples_2.size(); i++) {
                monument.animation.textures.emplace_back(ripples_2[i]);
            }
        }
        else if (monument.type == MonumentType::REPELLOR) {
            monument.animation.type = AnimationType::FORWARD;
            for (int i = 0; i < ripples_2.size(); i++) {
                monument.animation.textures.emplace_back(ripples_2[i]);
            }
        }
        else if (monument.type == MonumentType::GROWTH || monument.type == MonumentType::SPEEDUP) {
            monument.animation.type = AnimationType::HIT_AND_RUN;
            for (int i = 0; i < ripples_3.size(); i++) {
                monument.animation.textures.emplace_back(ripples_3[i]);
            }
        }
        else {
            for (int i = 0; i < ripples_1.size(); i++) {
                monument.animation.textures.emplace_back(ripples_1[i]);
            }
        }

        monument.frames_last_seen = 300;
    }
    
    init_physics();
    for (int i = 0; i < 10; i++) {
        Ant ant{};
        ant.init(random_float(0.f, 1920.f), random_float(0.f, 1080.f), Species::Spider);
        ants.emplace_back(ant);
    }
    for (int i = 0; i < 4; i++) {
        Ant ant{};
        ant.init(random_float(0.f, 1920.f), random_float(0.f, 1080.f), Species::Deer);
        ants.emplace_back(ant);
    }
    for (int i = 0; i < 2; i++) {
        Ant ant{};
        ant.init(random_float(0.f, 1920.f), random_float(0.f, 1080.f), Species::Frog);
        ants.emplace_back(ant);
    }

    for (const b2Vec2& tree_position : tree_positions) {
        Tree tree{};
        tree.init(tree_position.x, tree_position.y, true);
        trees.emplace_back(tree);
    }

    Uint64 time = SDL_GetTicks();
    
    while (true) {
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            continue;
        }

        Uint64 new_time = SDL_GetTicks();
        double deltatime = (new_time - time) / 1000.f;
        time = new_time;

        deltatime *= 3.f;

        start_render();

        SDL_LockMutex(mutex);
        bool should_refresh_monuments = detected_strucutures_dirty;
        if (detected_strucutures_dirty) {
            for (int i = 0; i < detected_structures.size(); i++) {
                monuments[detected_structures[i].id].frames_last_seen = 0;
                monuments[detected_structures[i].id].position = detected_structures[i].position;
                monuments[detected_structures[i].id].angle = detected_structures[i].angle;
            }
            detected_strucutures_dirty = false;
        }
        SDL_UnlockMutex(mutex);

        if (should_refresh_monuments) {
            for (int i = 0; i < NUMBER_OF_MONUMENTS; i++) {
                if (monuments[i].frames_last_seen == 0) {
                    move_monument(i, monuments[i].position);

                    //static constexpr float MONUMENT_DESTROY_RADIUS = (MONUMENT_LENGTH / 2.f) - 5.f;
                    //for (Ant& ant : ants) {
                    //    if (b2Distance(b2Body_GetPosition(ant.body_id), monuments[i].position) < MONUMENT_DESTROY_RADIUS) {
                    //        ant.dead = true;
                    //    }
                    //}
                    //for (Tree& tree : trees) {
                    //    if (b2Distance(b2Body_GetPosition(tree.body_id), monuments[i].position) - Tree::TREE_SIZE/2.f < MONUMENT_LENGTH/2.f) {
                    //        tree.dead = true;
                    //    }
                    //}
                }
            }
        }

        static float spider_extinction_timer = 0.f;
        static float deer_extinction_timer = 0.f;
        static float frog_extinction_timer = 0.f;
        static float tree_extinction_timer = 0.f;

        constexpr int too_many_spiders = 50;
        constexpr int min_spiders = 5;
        constexpr int min_deer = 4;
        constexpr int min_frogs = 3;
        constexpr int min_trees = 4;

        int number_of_spiders = 0;
        int number_of_deer = 0;
        int number_of_frogs = 0;
        for (Ant& ant : ants) {
            if (ant.species == Species::Spider) {
                number_of_spiders++;
            }
            else if (ant.species == Species::Deer) {
                number_of_deer++;
            }
            else if (ant.species == Species::Frog) {
                number_of_frogs++;
            }
        }
        spider_extinction_timer = number_of_spiders == 0 ? spider_extinction_timer + deltatime : 0.f;
        deer_extinction_timer = number_of_deer < min_deer ? deer_extinction_timer + deltatime : 0.f;
        frog_extinction_timer = number_of_frogs < min_frogs ? frog_extinction_timer + deltatime : 0.f;
        tree_extinction_timer = trees.size() == 0 ? tree_extinction_timer + deltatime : 0.f;

        if (spider_extinction_timer > 60.f) {
            spider_extinction_timer = 0.f;
            for (int i = 0; i < min_spiders - number_of_spiders; i++) {
                Ant ant{};
                b2Vec2 position = random_position_on_edge();
                ant.init(position.x, position.y, Species::Spider);
                ants.emplace_back(ant);
            }
        }
        if (deer_extinction_timer > 60.f) {
            deer_extinction_timer = 0.f;
            for (int i = 0; i < min_deer - number_of_deer; i++) {
                Ant ant{};
                b2Vec2 position = random_position_on_edge();
                ant.init(position.x, position.y, Species::Deer);
                ants.emplace_back(ant);
            }
        }
        if (frog_extinction_timer > 60.f) {
            frog_extinction_timer = 0.f;
            for (int i = 0; i < min_frogs - number_of_frogs; i++) {
                Ant ant{};
                b2Vec2 position = random_position_on_edge();
                ant.init(position.x, position.y, Species::Frog);
                ants.emplace_back(ant);
            }
        }
        if (tree_extinction_timer > 60.f) {
            tree_extinction_timer = 0.f;
            for (int i = 0; i < (4 - (int)trees.size()); i++) {
                Tree tree{};
                tree.init(random_float(0.f + Tree::TREE_MARGIN, get_screen_width() - Tree::TREE_MARGIN), random_float(0.f + Tree::TREE_MARGIN, get_screen_height() - Tree::TREE_MARGIN), false);
                trees.emplace_back(tree);
            }
        }

        static float bird_timer = 0.f;
        bird_timer += deltatime;
        if (bird_timer > 30.f) {
            bird_timer = 0.f;
            b2Vec2 random_position = random_position_on_edge();
            b2Vec2 random_velocity = b2Normalize(b2Vec2{ random_float(0.f, get_screen_width()), random_float(0.f, get_screen_height()) } - random_position);
            spawn_bird(random_position, random_velocity);
        }
        static float bird_tree_timer = 0.f;
        bird_tree_timer -= deltatime;

        update_physics(deltatime);
        for (Ant& ant : ants) {
            b2Vec2 position = b2Body_GetPosition(ant.body_id);
            float local_speedup = get_local_speedup(position, false);
            float local_deltatime = deltatime * local_speedup;
            ant.health -= local_deltatime;
            if (ant.health <= 0.f) ant.dead = true;
            ant.lifespan -= local_deltatime;
            if (ant.lifespan <= 0.f) ant.dead = true;
            if (position.x > get_screen_width() || position.x < 0 || position.y < 0 || position.y > get_screen_height()) {
                ant.dead = true;
            }
            ant.animation.update((local_deltatime* random_float(0.5f, 1.5f)) / 4.f);
            ant.cooldown_timer += local_deltatime;
            ant.direction_timer -= local_deltatime;

            if (ant.species == Species::Spider || ant.species == Species::Deer) {
                if (ant.direction_timer < 0.f) {
                    ant.direction_timer = random_float(3.f, 6.f);
                    ant.intended_direction = b2Normalize(b2RotateVector(b2MakeRot(random_float(-degtorad(30), degtorad(30))), b2Body_GetLinearVelocity(ant.body_id)));
                }
                if (ant.health < 20.f && trees.size() > 0) {
                    ant.intended_direction = b2Normalize(get_closest_tree_position(position, nullptr) - position) * 2.f;
                }
                else if (ant.cooldown_timer > 40.f && ant.health > 60.f && 
                        ((ant.species == Species::Spider && number_of_spiders > 1) || (ant.species == Species::Deer && number_of_deer > 1)) ||
                        (ant.species == Species::Spider && ant.cooldown_timer > 12.f && number_of_spiders < min_spiders * 2)) {
                    ant.intended_direction = b2Normalize(get_closest_ant_position(position, &ant, ant.species) - position) * 2.f;
                }
                if (ant.species == Species::Spider && number_of_frogs > 0) {
                    b2Vec2 closest_predator_to_me = position - get_closest_ant_position(position, &ant, Species::Frog);
                    if (b2Length(closest_predator_to_me) < 100.f) {
                        ant.intended_direction = b2Normalize(closest_predator_to_me);
                    }
                }

                attract_ant(ant);

                float decay = ant.species == Species::Deer ? 0.5f : 1.f;
                ant.velocity = exponential_decay(ant.velocity, ant.intended_direction, decay, local_deltatime);
                b2Body_SetLinearVelocity(ant.body_id, ant.velocity * ant.speed * local_speedup);
                ant.animation.framerate = b2Length(ant.velocity * ant.speed) / 4.5f;
            }
            else if (ant.species == Species::Frog) {
                if (ant.direction_timer < 0.f) {
                    ant.direction_timer = random_float(1.f, 3.f);
                    ant.intended_direction = b2Normalize(b2RotateVector(b2MakeRot(random_float(-degtorad(60), degtorad(60))), b2Body_GetLinearVelocity(ant.body_id)));
                }
                if (ant.health < 35.f && number_of_spiders > 0 || number_of_spiders > too_many_spiders) {
                    ant.intended_direction = b2Normalize(get_closest_ant_position(position, &ant, Species::Spider) - position) * 3.f;
                }
                else if (ant.cooldown_timer > 40.f && ant.health > 60.f && number_of_frogs > 1) {
                    ant.intended_direction = b2Normalize(get_closest_ant_position(position, &ant, ant.species) - position) * 2.f;
                }

                for (const Attractor& attractor : attractors) {
                    if (attractor.species != ant.species) continue;
                    b2Vec2 me_to_attractor = attractor.position - position;
                    if (b2Length(me_to_attractor) < attractor.power) {
                        ant.intended_direction = b2Normalize(me_to_attractor);
                    }
                }

                attract_ant(ant);

                float animation_coeff = (0.7f + (ant.animation.index / (ant.animation.textures.size() - 1)) * 0.7f);
                ant.velocity = exponential_decay(ant.velocity, ant.intended_direction, 1.f, local_deltatime);
                b2Body_SetLinearVelocity(ant.body_id, ant.velocity * ant.speed * animation_coeff * local_speedup);
            }

            if (ant.species == Species::Bird) {
                ant.animation.framerate = random_float(10.f, 20.f);
                if (bird_tree_timer < 0.f) {
                    bird_tree_timer = random_float(10.f, 20.f);
                    Tree tree{};
                    tree.init(position.x, position.y, false);
                    trees.emplace_back(tree);
                }
            }

            constexpr float time_to_grow_up = 40.f;
            constexpr float starting_size = 0.4f;
            float alive_time = ant.start_lifespan - ant.lifespan;
            float baby_scale = alive_time > time_to_grow_up ? 1.f : starting_size + (alive_time / time_to_grow_up) * (1.f - starting_size);
            if (ant.species != Species::Bird) {
                SDL_SetTextureColorMod(ant.animation.get_texture(), ant.r * 255, ant.g * 255, ant.b * 255);
                render_entity(position.x, position.y, std::atan2(ant.velocity.y, ant.velocity.x), ant.w * ant.scale * baby_scale, ant.h * ant.scale * baby_scale, ant.animation.get_texture());
            }
            //DrawLine(position.x, position.y, position.x + ant.velocity.x * 50, position.y + ant.velocity.y * 50);
        }

        std::vector<b2Vec2> new_ants{};
        std::vector<Species> new_ants_species{};
        std::vector<float> new_ant_healths{};
        auto events = b2World_GetContactEvents(world_id);
        for (int i = 0; i < events.beginCount; i++) {
            auto body_a = b2Shape_GetBody(events.beginEvents[i].shapeIdA);
            auto body_b = b2Shape_GetBody(events.beginEvents[i].shapeIdB);
            std::vector<Ant*> hit_ants{};
            std::vector<Tree*> hit_trees{};
            for (Ant& ant : ants) {
                if (B2_ID_EQUALS(ant.body_id, body_a) || B2_ID_EQUALS(ant.body_id, body_b)) {
                    ant.intended_direction = b2RotateVector(b2MakeRot(random_float(-degtorad(90), degtorad(270))), ant.intended_direction);
                    hit_ants.emplace_back(&ant);
                }
            }
            for (Tree& tree : trees) {
                if (B2_ID_EQUALS(tree.body_id, body_a) || B2_ID_EQUALS(tree.body_id, body_b)) {
                    hit_trees.emplace_back(&tree);
                }
            }
            if (hit_ants.size() == 2) { // Collision was between 2 ants of same species
                if (hit_ants[0]->species == hit_ants[1]->species) {
                    if (random_float(0.f, 1.f) < hit_ants[0]->reproduce_chance && hit_ants[0]->cooldown_timer > 7.f && hit_ants[1]->cooldown_timer > 7.f) {
                        b2Vec2 position = b2Lerp(b2Body_GetPosition(body_a), b2Body_GetPosition(body_b), 0.5);
                        hit_ants[0]->health /= 1.2f;
                        hit_ants[1]->health /= 1.2f;
                        new_ants.emplace_back(position);
                        new_ants_species.emplace_back(hit_ants[0]->species);
                        new_ant_healths.emplace_back(hit_ants[0]->health);
                    }
                    hit_ants[0]->cooldown_timer = 0.f;
                    hit_ants[1]->cooldown_timer = 0.f;
                }
                if ((hit_ants[0]->species == Species::Frog && hit_ants[1]->species == Species::Spider) ||
                    (hit_ants[1]->species == Species::Frog && hit_ants[0]->species == Species::Spider)) {
                    Ant* spider = hit_ants[0]->species == Species::Spider ? hit_ants[0] : hit_ants[1];
                    Ant* frog = hit_ants[0]->species == Species::Frog ? hit_ants[0] : hit_ants[1];
                    spider->dead = true;
                    frog->heal(random_float(40.f, 50.f));
                    frog->animation.eating_timer = 0.25f;
                }
            }
            if (hit_trees.size() == 1 && hit_ants.size() == 1 && hit_ants[0]->species != Species::Frog) {
                if (hit_trees[0]->food.size() > 0) {
                    hit_trees[0]->food.erase(hit_trees[0]->food.end() - 1, hit_trees[0]->food.end());
                    hit_ants[0]->heal(random_float(30.f, 50.f));
                    hit_ants[0]->animation.eating_timer = 0.25f;
                }
                hit_trees[0]->health--;
                if (hit_trees[0]->health <= 0) {
                    hit_trees[0]->dead = true;
                }
            }
        }
        for (int i = 0; i < new_ants.size(); i++) {
            if (ants.size() > 200) {
                ants[random_integer(0, ants.size() - 2)].dead = true;
            }
            ants.emplace_back();
            ants[ants.size() - 1].init(new_ants[i].x, new_ants[i].y, new_ants_species[i]);
            ants[ants.size() - 1].health = new_ant_healths[i];
        }

        b2SensorEvents sensorEvents = b2World_GetSensorEvents(world_id);
        for (int i = 0; i < sensorEvents.beginCount; ++i)
        {
            b2BodyId visitor_body = b2Shape_GetBody(sensorEvents.beginEvents[i].visitorShapeId);
            for (Tree& tree : trees) {
                if (B2_ID_EQUALS(tree.body_id, visitor_body)) {
                    tree.add_food();
                }
            }
        }
        

        for (int i = 0; i < trees.size(); i++) {
            b2Pos position = b2Body_GetPosition(trees[i].body_id);
            float local_deltatime = deltatime * get_local_speedup(position, true);
            trees[i].animation.update(local_deltatime);
            if (position.x > get_screen_width() - Tree::TREE_MARGIN || position.x < 0 + Tree::TREE_MARGIN || position.y < 0 + Tree::TREE_MARGIN || position.y > get_screen_height() - Tree::TREE_MARGIN) trees[i].dead = true;
            SDL_SetTextureColorMod(trees[i].animation.get_texture(), trees[i].r * 255, trees[i].g * 255, trees[i].b * 255);
            const float tree_size = Tree::TREE_SIZE * trees[i].scale;
            if (trees[i].dead) continue;
            render_entity(position.x, position.y, b2Rot_GetAngle(b2Body_GetRotation(trees[i].body_id)), tree_size, tree_size, trees[i].animation.get_texture());

            trees[i].grow_timer -= local_deltatime;
            if (trees[i].grow_timer < 0.f) {
                if (trees.size() > 50) {
                    trees[random_integer(0, trees.size() - 2)].dead = true;
                }
                trees[i].reset_grow_timer(trees.size());
                b2Vec2 farthest_random_position;
                float farthest_tree_distance = 0.f;
                for (int j = 0; j < 10; j++) {
                    b2Vec2 new_position = position + random_direction() * (tree_size / 3.f);
                    float distance = b2Length(get_closest_tree_position(new_position, &trees[i]) - new_position);
                    if (distance > farthest_tree_distance) {
                        farthest_tree_distance = distance;
                        farthest_random_position = new_position;
                    }
                }
                if (farthest_tree_distance > Tree::TREE_SIZE / 2.f) {
                    trees.emplace_back();
                    trees[trees.size() - 1].init(farthest_random_position.x, farthest_random_position.y, true);
                }
            }

            trees[i].death_timer -= local_deltatime;
            if (trees[i].death_timer < 0.f) {
                trees[i].dead = true;
            }

            for (Food& food : trees[i].food) {
                SDL_Texture* food_texture = fruit[food.type];
                SDL_SetTextureColorMod(food_texture, food.r * 255, food.g * 255, food.b * 255);
                render_entity(food.position.x, food.position.y, food.rotation, 15, 15, food_texture);
            }
        }

        for (Ant& ant : ants) {
            if (ant.species == Species::Bird) {
                b2Vec2 position = b2Body_GetPosition(ant.body_id);
                render_entity(position.x, position.y, std::atan2(ant.velocity.y, ant.velocity.x), ant.w * ant.scale, ant.h * ant.scale, ant.animation.get_texture());
            }
        }

        static constexpr size_t FRAMES_UNTIL_DISABLE = 10;
        if (should_refresh_monuments) {
            for (int i = 0; i < NUMBER_OF_MONUMENTS; i++) {
                if (monuments[i].frames_last_seen > FRAMES_UNTIL_DISABLE) {
                    continue;
                }
                monuments[i].frames_last_seen++;
                if (monuments[i].frames_last_seen == FRAMES_UNTIL_DISABLE) {
                    disable_monument(i);
                }
            }
        }

        static float spawner_timers[NUMBER_OF_MONUMENTS] = {};
        attractors.clear();
        speedups.clear();
        for (int i = 0; i < NUMBER_OF_MONUMENTS; i++) {
            if (is_monument_enabled(i)) {
                for (Tree& tree : trees) {
                    if (b2Distance(b2Body_GetPosition(tree.body_id), monuments[i].position) - Tree::TREE_SIZE / 2.f < MONUMENT_LENGTH / 2.f) {
                        tree.dead = true;
                    }
                }
                float local_deltatime = deltatime * get_local_speedup(monuments[i].position, false);
                monuments[i].animation.update(local_deltatime);
                render_entity(monuments[i].position.x, monuments[i].position.y, monuments[i].angle, 1000, 1000, monuments[i].animation.get_texture());

                if (monuments[i].type == MonumentType::ATTRACTOR) {
                    attractors.emplace_back(Attractor{ AttractorType::ATTRACT, monuments[i].position, 500.f * monuments[i].value, monuments[i].species});
                }
                else if (monuments[i].type == MonumentType::REPELLOR) {
                    attractors.emplace_back(Attractor{ AttractorType::REPEL, monuments[i].position, 500.f * monuments[i].value, monuments[i].species });
                }
                else if (monuments[i].type == MonumentType::KILL_SPECIES) {
                    attractors.emplace_back(Attractor{ AttractorType::KILL, monuments[i].position, 500.f * monuments[i].value, monuments[i].species });
                }
                else if (monuments[i].type == MonumentType::SPAWNER) {
                    spawner_timers[i] += local_deltatime;
                    if (spawner_timers[i] > 4.f / monuments[i].value) {
                        spawner_timers[i] = 0.f;
                        Ant ant{};
                        b2Vec2 spawn_point = monuments[i].position + random_direction() * (MONUMENT_LENGTH / 2.f);
                        ant.init(spawn_point.x, spawn_point.y, monuments[i].species);
                        ants.emplace_back(ant);
                    }
                } 
                else if (monuments[i].type == MonumentType::SWARM) {
                    spawner_timers[i] += local_deltatime;
                    if (spawner_timers[i] > 4.f / monuments[i].value) {
                        spawner_timers[i] = 0.f;
                        b2Vec2 position = random_position_on_edge();
                        spawn_bird(position, b2Normalize((monuments[i].position + random_direction() * MONUMENT_LENGTH) - position));
                    }
                }
                else if (monuments[i].type == MonumentType::SPEEDUP) {
                    speedups.emplace_back(Speedup{monuments[i].value, monuments[i].position, 300.f, false});
                }
                else if (monuments[i].type == MonumentType::GROWTH) {
                    speedups.emplace_back(Speedup{ monuments[i].value, monuments[i].position, 300.f, true });
                }
                else if (monuments[i].type == MonumentType::TSTS) {
                    spawner_timers[i] += local_deltatime;
                    if (spawner_timers[i] > 4.f / monuments[i].value) {
                        spawner_timers[i] = 0.f;
                        Ant ant{};
                        b2Vec2 spawn_point = monuments[i].position + random_direction() * (MONUMENT_LENGTH / 2.f);
                        ant.is_tsts = true;
                        ant.init(spawn_point.x, spawn_point.y, monuments[i].species);
                        ants.emplace_back(ant);
                    }
                }
            }
        }

        for (Ant& ant : ants) {
            if (ant.dead) {
                ant.destroy();
            }
        }
        for (Tree& tree : trees) {
            if (tree.dead) {
                tree.destroy();
            }
        }
        auto remove_iter = std::remove_if(ants.begin(), ants.end(), [](const Ant& ant) {return ant.dead; });
        ants.erase(remove_iter, ants.end());
        auto remove_iter_tree = std::remove_if(trees.begin(), trees.end(), [](const Tree& tree) {return tree.dead; });
        trees.erase(remove_iter_tree, trees.end());

        //std::cout << 1.f / deltatime << "\n";

        for (int i = 0; i < NUMBER_OF_MONUMENTS; i++) {
            if (is_monument_enabled(i)) {
                //draw_rect(monuments[i].position.x, monuments[i].position.y, MONUMENT_LENGTH, MONUMENT_LENGTH);
                render_entity(monuments[i].position.x, monuments[i].position.y, monuments[i].angle, MONUMENT_LENGTH, MONUMENT_LENGTH, square);
            }
        }

        end_render();

        //cv::imshow(WINDOW, frame);
        //char c = (char)cv::waitKey(1);
    }
}
