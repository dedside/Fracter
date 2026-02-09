#include "App.h"
#include "Renderer.h"
#include "TextRenderer.h"
#include "Input.h"
#include "Camera.h"
#include "UI.h"
#include "EntityManager.h"
#include "PhysicsWorld.h"
#include "RigidBodyRenderer.h"
#include "ImpactTool.h"
#include "GrabTool.h"
#include "FractureSystem.h"
#include "RigidBodyFactory.h"
#include "TerrainManager.h"
#include "TerrainRenderer.h"
#include "ShapeDrawingTool.h"
#include "EntityDebugRenderer.h"
#include "GeometryUtils.h"
#include <iostream>

// GLFW error callback
static void glfwErrorCallback(int error, const char* description) {
    std::cerr << "GLFW Error " << error << ": " << description << std::endl;
}

// App static member callback for framebuffer resize
void App::framebufferSizeCallback(GLFWwindow* window, int width, int height) {
    App* app = static_cast<App*>(glfwGetWindowUserPointer(window));
    if (app && app->m_renderer) {
        app->m_renderer->onWindowResize(width, height);
    }
}

App::App(int width, int height, const char* title)
    : m_window(nullptr)
    , m_width(width)
    , m_height(height)
    , m_title(title)
    , m_lastFrameTime(0.0f)
    , m_currentMode(ToolMode::Impact)
    , m_visualizeFracture(false)
    , m_entityDebugMode(false)
{
    init();
}

App::~App() {
    cleanup();
}

void App::init() {
    // Set error callback before initialization
    glfwSetErrorCallback(glfwErrorCallback);

    // Initialize GLFW
    if (!glfwInit()) {
        std::cerr << "Failed to initialize GLFW" << std::endl;
        return;
    }

    // Configure GLFW
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

#ifdef __APPLE__
    glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GL_TRUE);
#endif

    // Create window
    m_window = glfwCreateWindow(m_width, m_height, m_title, nullptr, nullptr);
    if (!m_window) {
        std::cerr << "Failed to create GLFW window" << std::endl;
        glfwTerminate();
        return;
    }

    // Set window user pointer to this App instance for callbacks
    glfwSetWindowUserPointer(m_window, this);

    // Set framebuffer resize callback
    glfwSetFramebufferSizeCallback(m_window, App::framebufferSizeCallback);

    // Make OpenGL context current
    glfwMakeContextCurrent(m_window);

    // Initialize GLEW
    glewExperimental = GL_TRUE;
    GLenum err = glewInit();
    if (err != GLEW_OK) {
        std::cerr << "Failed to initialize GLEW: " << glewGetErrorString(err) << std::endl;
        glfwDestroyWindow(m_window);
        glfwTerminate();
        return;
    }

    // Enable VSync
    glfwSwapInterval(1);

    // Enable blending for transparency
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    // Print OpenGL version
    std::cout << "OpenGL Version: " << glGetString(GL_VERSION) << std::endl;

    // Create core systems
    m_renderer = std::make_unique<Renderer>(m_window, m_width, m_height);
    m_input = std::make_unique<Input>(m_window, m_renderer.get());
    m_camera = std::make_unique<Camera>(m_renderer.get());
    m_ui = std::make_unique<UI>(m_renderer.get());

    // Create physics and entity systems
    m_entityManager = std::make_unique<EntityManager>();
    m_physicsWorld = std::make_unique<PhysicsWorld>();

    // Create fracture system
    m_fractureSystem = std::make_unique<FractureSystem>(m_entityManager.get(), m_physicsWorld.get());

    // Create renderers
    m_rigidBodyRenderer = std::make_unique<RigidBodyRenderer>(m_renderer.get(), m_physicsWorld.get());

    // Create impact tool
    m_impactTool = std::make_unique<ImpactTool>(m_renderer.get(), m_physicsWorld.get(), m_fractureSystem.get());

    // Create grab tool
    m_grabTool = std::make_unique<GrabTool>(m_renderer.get(), m_physicsWorld.get());

    // Create shape drawing tool
    m_shapeDrawingTool = std::make_unique<ShapeDrawingTool>(m_renderer.get(), m_entityManager.get(), m_physicsWorld.get());

    // Create entity debug renderer using UI's text renderer
    m_entityDebugRenderer = std::make_unique<EntityDebugRenderer>(
        m_renderer.get(),
        m_physicsWorld.get(),
        m_ui->getTextRenderer()
    );

    // Create terrain system
    m_terrainManager = std::make_unique<TerrainManager>();
    m_terrainRenderer = std::make_unique<TerrainRenderer>(m_terrainManager.get(), m_renderer.get());

    // Link terrain to physics
    m_physicsWorld->setTerrainManager(m_terrainManager.get());

    // Setup terrain
    setupTerrain();

    // Create UI layout
    m_layout = m_ui->createLayout("PhysicsUI");
    m_layout->activate();

    // Drawing mode buttons
    m_layout->addButton(
        glm::vec2(10, 10),
        glm::vec2(180, 40),
        glm::vec4(0.3f, 0.6f, 0.9f, 1.0f),
        "Rectangle Mode",
        [this]() {
            m_currentMode = ToolMode::Drawing;
            m_shapeDrawingTool->setMode(DrawingMode::Rectangle);
            std::cout << "Switched to Rectangle Drawing Mode" << std::endl;
        }
    );

    m_layout->addButton(
        glm::vec2(10, 60),
        glm::vec2(180, 40),
        glm::vec4(0.6f, 0.4f, 0.8f, 1.0f),
        "Polygon Mode",
        [this]() {
            m_currentMode = ToolMode::Drawing;
            m_shapeDrawingTool->setMode(DrawingMode::Polygon);
            std::cout << "Switched to Polygon Drawing Mode" << std::endl;
        }
    );

    m_layout->addButton(
        glm::vec2(10, 110),
        glm::vec2(180, 40),
        glm::vec4(0.8f, 0.6f, 0.3f, 1.0f),
        "Triangle Mode",
        [this]() {
            m_currentMode = ToolMode::Drawing;
            m_shapeDrawingTool->setMode(DrawingMode::Triangle);
            std::cout << "Switched to Triangle Drawing Mode" << std::endl;
        }
    );

    // Tool mode buttons
    m_layout->addButton(
        glm::vec2(10, 210),
        glm::vec2(180, 40),
        glm::vec4(1.0f, 0.3f, 0.0f, 1.0f),
        "Impact Mode",
        [this]() {
            m_currentMode = ToolMode::Impact;
            m_shapeDrawingTool->setMode(DrawingMode::None);
            std::cout << "Switched to Impact Mode" << std::endl;
        }
    );

    m_layout->addButton(
        glm::vec2(10, 260),
        glm::vec2(180, 40),
        glm::vec4(0.0f, 0.8f, 0.3f, 1.0f),
        "Grab Mode",
        [this]() {
            m_currentMode = ToolMode::Grab;
            m_shapeDrawingTool->setMode(DrawingMode::None);
            std::cout << "Switched to Grab Mode" << std::endl;
        }
    );

    // Entity info button
    m_layout->addButton(
        glm::vec2(10, 310),
        glm::vec2(180, 40),
        glm::vec4(0.8f, 0.8f, 0.2f, 1.0f),
        "Entity Info",
        [this]() {
            m_entityDebugMode = !m_entityDebugMode;
            m_entityDebugRenderer->setEnabled(m_entityDebugMode);

            if (m_entityDebugMode) {
                std::cout << "Entity Debug Mode ENABLED - Right-click entity to inspect" << std::endl;
            }
            else {
                std::cout << "Entity Debug Mode DISABLED" << std::endl;
                m_entityDebugRenderer->setSelectedEntity(0);
            }
        }
    );

    // Clear button
    m_layout->addButton(
        glm::vec2(10, 160),
        glm::vec2(180, 40),
        glm::vec4(0.8f, 0.3f, 0.3f, 1.0f),
        "Clear All Objects",
        [this]() {
            for (const auto& [id, entity] : m_entityManager->getEntities()) {
                m_physicsWorld->removeRigidBody(id);
            }
            m_entityManager->clear();
            std::cout << "Cleared all objects" << std::endl;
        }
    );

    // Visualization toggle
    m_layout->addToggle(
        glm::vec2(10, 360),
        glm::vec2(180, 40),
        glm::vec4(0.5f, 0.3f, 0.8f, 1.0f),
        "Visualize Fracture",
        false,
        [this](bool enabled) {
            m_visualizeFracture = enabled;
            m_impactTool->setVisualizeMode(enabled);

            if (enabled) {
                std::cout << "Visualization mode ENABLED" << std::endl;
            }
            else {
                m_impactTool->applyVisualizedFracture();
                std::cout << "Visualization mode DISABLED" << std::endl;
            }
        }
    );

    // ===== FRACTURE SETTINGS SLIDERS =====
    FractureSettings& settings = m_fractureSystem->getSettings();

    // Chip settings
    m_layout->addSlider(
        glm::vec2(10, 420),
        glm::vec2(180, 20),
        glm::vec4(0.4f, 0.5f, 0.6f, 1.0f),
        "Chip Polygon Min",
        3.0f, 8.0f, (float)settings.chipPolygonMin,
        [this](float value) {
            m_fractureSystem->getSettings().chipPolygonMin = (int)value;
        }
    );

    m_layout->addSlider(
        glm::vec2(10, 460),
        glm::vec2(180, 20),
        glm::vec4(0.4f, 0.5f, 0.6f, 1.0f),
        "Chip Polygon Max",
        5.0f, 12.0f, (float)settings.chipPolygonMax,
        [this](float value) {
            m_fractureSystem->getSettings().chipPolygonMax = (int)value;
        }
    );

    m_layout->addSlider(
        glm::vec2(10, 500),
        glm::vec2(180, 20),
        glm::vec4(0.4f, 0.5f, 0.6f, 1.0f),
        "Chip Size Ratio",
        0.1f, 0.6f, settings.chipSizeToStrength,
        [this](float value) {
            m_fractureSystem->getSettings().chipSizeToStrength = value;
        }
    );

    m_layout->addSlider(
        glm::vec2(10, 540),
        glm::vec2(180, 20),
        glm::vec4(0.4f, 0.5f, 0.6f, 1.0f),
        "Impact Dist Max",
        0.1f, 1.0f, settings.impactDistMax,
        [this](float value) {
            m_fractureSystem->getSettings().impactDistMax = value;
        }
    );

    m_layout->addSlider(
        glm::vec2(10, 580),
        glm::vec2(180, 20),
        glm::vec4(0.4f, 0.5f, 0.6f, 1.0f),
        "Impact Radius Ratio",
        0.1f, 1.5f, settings.impactStrengthToRadiusRatio,
        [this](float value) {
            m_fractureSystem->getSettings().impactStrengthToRadiusRatio = value;
        }
    );

    // ===== VORONOI CRACK SETTINGS =====
    m_layout->addSlider(
        glm::vec2(200, 10),
        glm::vec2(180, 20),
        glm::vec4(0.4f, 0.5f, 0.6f, 1.0f),
        "Voronoi Site Count",
        3.0f, 30.0f, (float)settings.voronoiSiteCount,
        [this](float value) {
            m_fractureSystem->getSettings().voronoiSiteCount = (int)value;
        }
    );

    m_layout->addSlider(
        glm::vec2(200, 50),
        glm::vec2(180, 20),
        glm::vec4(0.4f, 0.5f, 0.6f, 1.0f),
        "Crack Edge Probability",
        0.0f, 1.0f, settings.crackEdgeProbability,
        [this](float value) {
            m_fractureSystem->getSettings().crackEdgeProbability = value;
        }
    );

    m_layout->addSlider(
        glm::vec2(200, 90),
        glm::vec2(180, 20),
        glm::vec4(0.4f, 0.5f, 0.6f, 1.0f),
        "Min Crack Length",
        0.01f, 0.5f, settings.minCrackLength,
        [this](float value) {
            m_fractureSystem->getSettings().minCrackLength = value;
        }
    );

    // ===== LEGACY CRACK SETTINGS (for alternate modes) =====
    m_layout->addSlider(
        glm::vec2(200, 140),
        glm::vec2(180, 20),
        glm::vec4(0.4f, 0.5f, 0.6f, 1.0f),
        "Max Crack Segments",
        5.0f, 50.0f, (float)settings.maxCrackSegments,
        [this](float value) {
            m_fractureSystem->getSettings().maxCrackSegments = (int)value;
        }
    );

    m_layout->addSlider(
        glm::vec2(200, 180),
        glm::vec2(180, 20),
        glm::vec4(0.4f, 0.5f, 0.6f, 1.0f),
        "Base Extension Chance",
        0.0f, 1.0f, settings.baseExtensionChance,
        [this](float value) {
            m_fractureSystem->getSettings().baseExtensionChance = value;
        }
    );

    m_layout->addSlider(
        glm::vec2(200, 220),
        glm::vec2(180, 20),
        glm::vec4(0.4f, 0.5f, 0.6f, 1.0f),
        "Extension Falloff",
        0.0f, 1.0f, settings.extensionFalloff,
        [this](float value) {
            m_fractureSystem->getSettings().extensionFalloff = value;
        }
    );

    m_layout->addSlider(
        glm::vec2(200, 260),
        glm::vec2(180, 20),
        glm::vec4(0.4f, 0.5f, 0.6f, 1.0f),
        "Max Crack Generations",
        1.0f, 10.0f, (float)settings.maxCrackGenerations,
        [this](float value) {
            m_fractureSystem->getSettings().maxCrackGenerations = (int)value;
        }
    );

    m_layout->addSlider(
        glm::vec2(200, 300),
        glm::vec2(180, 20),
        glm::vec4(0.4f, 0.5f, 0.6f, 1.0f),
        "Branch Probability",
        0.0f, 1.0f, settings.branchProbability,
        [this](float value) {
            m_fractureSystem->getSettings().branchProbability = value;
        }
    );

    // Spawn initial test objects
    spawnTestObjects();

    // Initialize last frame time
    m_lastFrameTime = static_cast<float>(glfwGetTime());

    std::cout << "\n=== Voronoi Fracture System ===\n";
    std::cout << "Controls:\n";
    std::cout << "  DRAWING MODES:\n";
    std::cout << "    RECTANGLE MODE:\n";
    std::cout << "      - Click and hold LMB, drag to size, release to create\n";
    std::cout << "    TRIANGLE MODE:\n";
    std::cout << "      - Click and hold LMB, drag to size, release to create\n";
    std::cout << "    POLYGON MODE:\n";
    std::cout << "      - LMB: Place vertex\n";
    std::cout << "      - RMB: Finalize polygon (min 3 vertices)\n";
    std::cout << "      - ESC: Cancel polygon\n";
    std::cout << "  IMPACT MODE:\n";
    std::cout << "    - Hold LEFT MOUSE and drag to draw impact vector\n";
    std::cout << "    - Preview shows fracture pattern while dragging\n";
    std::cout << "    - Release to apply impact and fracture the object\n";
    std::cout << "  VISUALIZATION MODE (toggle in UI):\n";
    std::cout << "    - Draw impact vector and release\n";
    std::cout << "    - Physics PAUSES, fracture pattern shown\n";
    std::cout << "    - Toggle off to apply fracture and resume physics\n";
    std::cout << "  GRAB MODE:\n";
    std::cout << "    - Click LEFT MOUSE to grab nearest object\n";
    std::cout << "    - Hold and drag to move object\n";
    std::cout << "    - Release to drop object\n";
    std::cout << "  CAMERA:\n";
    std::cout << "    - WASD: Move camera\n";
    std::cout << "    - Q/E: Zoom in/out\n";
    std::cout << "  ENTITY DEBUG MODE:\n";
    std::cout << "    - Click 'Entity Info' button to enable\n";
    std::cout << "    - RIGHT MOUSE: Select entity to inspect\n";
    std::cout << "    - View properties in bottom-right corner\n";
    std::cout << "    - Vertex indices shown with connecting lines\n";
    std::cout << "  ESC: Exit\n";
    std::cout << "====================================\n\n";
}

void App::run() {
    while (!shouldClose()) {
        float currentTime = static_cast<float>(glfwGetTime());
        float deltaTime = currentTime - m_lastFrameTime;
        m_lastFrameTime = currentTime;

        if (deltaTime > 0.05f) deltaTime = 0.05f;

        glfwPollEvents();
        processInput(deltaTime);
        m_input->update();
        update(deltaTime);
        render();
        glfwSwapBuffers(m_window);
    }
}

bool App::shouldClose() const {
    return glfwWindowShouldClose(m_window);
}

void App::processInput(float deltaTime) {
    if (Input::isKeyPressed(GLFW_KEY_ESCAPE)) {
        std::cout << "ESC pressed, closing window..." << std::endl;
        glfwSetWindowShouldClose(m_window, GLFW_TRUE);
    }

    // Camera movement (WASD)
    float moveSpeed = 5.0f;
    if (Input::isKeyDown(GLFW_KEY_W)) {
        m_camera->move(glm::vec2(0.0f, moveSpeed * deltaTime));
    }
    if (Input::isKeyDown(GLFW_KEY_S)) {
        m_camera->move(glm::vec2(0.0f, -moveSpeed * deltaTime));
    }
    if (Input::isKeyDown(GLFW_KEY_A)) {
        m_camera->move(glm::vec2(-moveSpeed * deltaTime, 0.0f));
    }
    if (Input::isKeyDown(GLFW_KEY_D)) {
        m_camera->move(glm::vec2(moveSpeed * deltaTime, 0.0f));
    }

    // Camera zoom (Q/E)
    if (Input::isKeyDown(GLFW_KEY_Q)) {
        m_camera->zoom(2.0f * deltaTime);
    }
    if (Input::isKeyDown(GLFW_KEY_E)) {
        m_camera->zoom(-2.0f * deltaTime);
    }

    if (m_currentMode == ToolMode::Impact) {
        m_impactTool->handleInput();
    }
    else if (m_currentMode == ToolMode::Grab) {
        m_grabTool->handleInput();
    }
    else if (m_currentMode == ToolMode::Drawing) {
        m_shapeDrawingTool->handleInput();
    }

    m_ui->handleInput();

    // Entity debug selection (right-click to select entity)
    if (m_entityDebugMode && Input::isMouseButtonPressed(GLFW_MOUSE_BUTTON_RIGHT)) {
        const glm::vec2* mouseWorld = Input::getMousePositionWorld();
        if (mouseWorld) {
            const auto& bodies = m_physicsWorld->getRigidBodies();
            EntityID selectedEntity = 0;

            for (const auto& [entityID, body] : bodies) {
                if (body->perimeterVertices.size() < 3) continue;

                std::vector<glm::vec2> worldVerts = body->getWorldPerimeterVertices();

                if (GeometryUtils::pointInPolygon(*mouseWorld, worldVerts)) {
                    selectedEntity = entityID;
                    break;
                }
            }

            m_entityDebugRenderer->setSelectedEntity(selectedEntity);
            if (selectedEntity != 0) {
                std::cout << "Selected entity " << selectedEntity << " for debugging" << std::endl;
            }
            else {
                std::cout << "No entity at cursor position" << std::endl;
            }
        }
    }
}

void App::update(float deltaTime) {
    m_camera->update(deltaTime);
    m_ui->update(deltaTime);
    m_entityManager->update();

    // Update physics (pause if visualizing fracture)
    bool shouldPausePhysics = m_visualizeFracture &&
        m_impactTool->getVisualizeMode() &&
        m_impactTool->hasVisualization();

    if (!shouldPausePhysics) {
        m_physicsWorld->update(deltaTime);
    }

    // Update active tool
    if (m_currentMode == ToolMode::Impact) {
        m_impactTool->update();
    }
    else if (m_currentMode == ToolMode::Grab) {
        m_grabTool->update();
    }
    else if (m_currentMode == ToolMode::Drawing) {
        m_shapeDrawingTool->update();
    }
}

void App::render() {
    m_renderer->clear(0.15f, 0.18f, 0.22f, 1.0f);
    m_terrainRenderer->render();
    m_rigidBodyRenderer->render();

    if (m_currentMode == ToolMode::Impact) {
        m_impactTool->render();
    }
    else if (m_currentMode == ToolMode::Grab) {
        m_grabTool->render();
    }
    else if (m_currentMode == ToolMode::Drawing) {
        m_shapeDrawingTool->render();
    }

    if (m_entityDebugMode) {
        m_entityDebugRenderer->render();
    }

    m_ui->render();
}

void App::cleanup() {
    if (m_window) {
        glfwDestroyWindow(m_window);
        m_window = nullptr;
    }
    glfwTerminate();
}

void App::setupTerrain() {
    m_terrainManager->createFlatGround(-4.0f, 50.0f);
    m_terrainManager->createPlatform(glm::vec2(-6.0f, -1.0f), 3.0f, 0.5f);
    m_terrainManager->createPlatform(glm::vec2(6.0f, 0.0f), 3.0f, 0.5f);
    m_terrainManager->createPlatform(glm::vec2(0.0f, 2.0f), 4.0f, 0.5f);
    m_terrainManager->createSlope(glm::vec2(-10.0f, -4.0f), glm::vec2(-8.0f, 0.0f), 0.5f);
    m_terrainManager->createSlope(glm::vec2(8.0f, -1.0f), glm::vec2(10.0f, -4.0f), 0.5f);
}

void App::spawnTestObjects() {
    RigidBodyFactory::createRectangle(
        m_entityManager.get(),
        m_physicsWorld.get(),
        glm::vec2(-2.0f, 2.0f),
        2.0f,
        1.5f,
        glm::vec4(0.7f, 0.5f, 0.3f, 1.0f)
    );

    RigidBodyFactory::createRandomPolygon(
        m_entityManager.get(),
        m_physicsWorld.get(),
        glm::vec2(2.0f, 3.0f),
        1.0f,
        6,
        glm::vec4(0.5f, 0.7f, 0.6f, 1.0f)
    );

    RigidBodyFactory::createTriangle(
        m_entityManager.get(),
        m_physicsWorld.get(),
        glm::vec2(0.0f, 1.0f),
        1.5f,
        glm::vec4(0.8f, 0.4f, 0.4f, 1.0f)
    );
}