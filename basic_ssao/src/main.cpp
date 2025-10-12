

#include "Core.hpp"
#include <vector>
#include <random>
 

extern "C" const char *__lsan_default_suppressions()
{
    return "leak:libSDL2\n"
           "leak:SDL_DBus\n";
}

int screenWidth = 1024;
int screenHeight = 768;

class QuadRenderer
{
private:
    GLuint quadVAO, quadVBO;

    void setupQuad()
    {
        float quadVertices[] = {
            // positions        // texture coords
            -1.0f, 1.0f, 0.0f, 0.0f, 1.0f,  // Top-left
            -1.0f, -1.0f, 0.0f, 0.0f, 0.0f, // Bottom-left
            1.0f, 1.0f, 0.0f, 1.0f, 1.0f,   // Top-right
            1.0f, -1.0f, 0.0f, 1.0f, 0.0f,  // Bottom-right
        };

        glGenVertexArrays(1, &quadVAO);
        glGenBuffers(1, &quadVBO);
        glBindVertexArray(quadVAO);
        glBindBuffer(GL_ARRAY_BUFFER, quadVBO);
        glBufferData(GL_ARRAY_BUFFER, sizeof(quadVertices), quadVertices, GL_STATIC_DRAW);

        // Position attribute (3 floats)
        glEnableVertexAttribArray(0);
        glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 5 * sizeof(float), (void *)0);

        // Texture coord attribute (2 floats)
        glEnableVertexAttribArray(1);
        glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 5 * sizeof(float), (void *)(3 * sizeof(float)));

        glBindVertexArray(0);
    }

public:
    QuadRenderer()
    {
        setupQuad();
    }
    void render()
    {
        glBindVertexArray(quadVAO);
        glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
        glBindVertexArray(0);
    }
};


// ===== GEOMETRY PASS SHADERS =====
const char *geometryVertexShader = R"(
#version 300 es
precision highp float;

layout(location = 0) in vec3 aPosition;
layout(location = 1) in vec3 aNormal;
layout(location = 2) in vec2 aTexCoord;

out vec3 FragPos;
out vec3 Normal;
out vec2 TexCoord;

uniform mat4 uModel;
uniform mat4 uView;
uniform mat4 uProjection;

void main() {
    vec4 viewPos = uView * uModel * vec4(aPosition, 1.0);
    FragPos = viewPos.xyz;
    Normal = mat3(transpose(inverse(uView * uModel))) * aNormal;
    TexCoord = aTexCoord;
    gl_Position = uProjection * viewPos;
}
)";

const char *geometryFragmentShader = R"(
#version 300 es
precision highp float;

in vec3 FragPos;
in vec3 Normal;
in vec2 TexCoord;

layout(location = 0) out vec3 gPosition;
layout(location = 1) out vec3 gNormal;
layout(location = 2) out vec4 gAlbedo;


uniform bool useTexture;
uniform sampler2D diffuseTexture;
uniform vec3 materialColor;

void main() {
    gPosition = FragPos;
    gNormal = normalize(Normal);
    
    vec3 albedo = materialColor;
    if (useTexture) {
        albedo = texture(diffuseTexture, TexCoord).rgb;
    }
    
    gAlbedo = vec4(albedo, 1.0);
}
)";

// ===== SSAO SHADERS =====
const char *ssaoVertexShader = R"(
#version 300 es
precision highp float;

layout(location = 0) in vec3 aPosition;
layout(location = 1) in vec2 aTexCoord;

out vec2 TexCoord;

void main() {
    TexCoord = aTexCoord;
    gl_Position = vec4(aPosition,  1.0);
}
)";

const char *ssaoFragmentShader = R"(
#version 300 es
precision highp float;

in vec2 TexCoord;
out float FragColor;

uniform sampler2D gPosition;
uniform sampler2D gNormal;
uniform sampler2D texNoise;

uniform vec3 samples[64];
uniform mat4 projection;
uniform vec2 noiseScale;

const int kernelSize = 64;
const float radius = 0.5;
const float bias = 0.025;

void main() {
    vec3 fragPos = texture(gPosition, TexCoord).xyz;
    vec3 normal = normalize(texture(gNormal, TexCoord).rgb);
    vec3 randomVec = normalize(texture(texNoise, TexCoord * noiseScale).xyz);
    
    // Criar TBN (tangent-bitangent-normal)
    vec3 tangent = normalize(randomVec - normal * dot(randomVec, normal));
    vec3 bitangent = cross(normal, tangent);
    mat3 TBN = mat3(tangent, bitangent, normal);
    
    float occlusion = 0.0;
    for(int i = 0; i < kernelSize; ++i) {
        // Sample position em view-space
        vec3 samplePos = TBN * samples[i];
        samplePos = fragPos + samplePos * radius;
        
        // Projetar sample position
        vec4 offset = vec4(samplePos, 1.0);
        offset = projection * offset;
        offset.xyz /= offset.w;
        offset.xyz = offset.xyz * 0.5 + 0.5;
        
        // Obter profundidade do sample
        float sampleDepth = texture(gPosition, offset.xy).z;
        
        // Range check & accumulate
        float rangeCheck = smoothstep(0.0, 1.0, radius / abs(fragPos.z - sampleDepth));
        occlusion += (sampleDepth >= samplePos.z + bias ? 1.0 : 0.0) * rangeCheck;
    }
    
    occlusion = 1.0 - (occlusion / float(kernelSize));
    FragColor = occlusion;
}
)";

// ===== BLUR SHADER (para suavizar SSAO) =====
const char *blurFragmentShader = R"(
#version 300 es
precision highp float;

in vec2 TexCoord;
out float FragColor;

uniform sampler2D ssaoInput;

void main() {
    vec2 texelSize = 1.0 / vec2(textureSize(ssaoInput, 0));
    float result = 0.0;
    for (int x = -2; x < 2; ++x) 
    {  
         for (int y = -2; y < 2; ++y) 
        {  
            vec2 offset = vec2(float(x), float(y)) * texelSize;
            result += texture(ssaoInput, TexCoord + offset).r;
        }
    }
    FragColor = result / (4.0 * 4.0);
}
)";

// ===== LIGHTING PASS SHADER =====
const char *lightingFragmentShader = R"(
#version 300 es
precision highp float;

in vec2 TexCoord;
out vec4 FragColor;

uniform sampler2D gPosition;
uniform sampler2D gNormal;
uniform sampler2D gAlbedo;
uniform sampler2D ssao;

struct Light {
    vec3 Position;
    vec3 Color;
    float Linear;
    float Quadratic;
};

uniform Light light;

void main() {
    vec3 FragPos = texture(gPosition, TexCoord).rgb;
    vec3 Normal = texture(gNormal, TexCoord).rgb;
    vec3 Albedo = texture(gAlbedo, TexCoord).rgb;
    float AmbientOcclusion = texture(ssao, TexCoord).r;
    
    // Ambient
    vec3 ambient = vec3(0.3 * Albedo * AmbientOcclusion);
    
    // Diffuse
    vec3 lightDir = normalize(light.Position - FragPos);
    vec3 diffuse = max(dot(Normal, lightDir), 0.0) * Albedo * light.Color;
    
    // Attenuation
    float distance = length(light.Position - FragPos);
    float attenuation = 1.0 / (1.0 + light.Linear * distance + light.Quadratic * distance * distance);
    
    diffuse *= attenuation;
    
    FragColor = vec4(ambient + diffuse, 1.0);
}
)";

const char *lightingFragmentShaderDebug = R"(
#version 300 es
precision highp float;

in vec2 TexCoord;
out vec4 FragColor;

uniform sampler2D gPosition;
uniform sampler2D gNormal;
uniform sampler2D gAlbedo;
uniform sampler2D ssao;

void main() {
    vec3 Albedo = texture(gAlbedo, TexCoord).rgb;
    float AmbientOcclusion = texture(ssao, TexCoord).r;
    
    // Debug: mostrar apenas o albedo multiplicado pelo AO
    FragColor = vec4(Albedo * AmbientOcclusion, 1.0);
    
    // Ou para ver apenas o SSAO:
    // FragColor = vec4(vec3(AmbientOcclusion), 1.0);
    
    // Ou para ver apenas o albedo:
    // FragColor = vec4(Albedo, 1.0);
}
)";

// ===== CLASSE SSAO =====
class SSAORenderer
{
public:
    GLuint gBuffer, gPosition, gNormal, gAlbedo;
    GLuint ssaoFBO, ssaoColorBuffer, ssaoBlurFBO, ssaoColorBufferBlur;
    GLuint noiseTexture;
    QuadRenderer quad;
    Shader *gemetry;
    Shader *ssao;
    Shader *blur;
    Shader *lighting;
 

private:
    int screenWidth, screenHeight;

    float lerp(float a, float b, float f)
    {
        return a + f * (b - a);
    }

public:
    std::vector<glm::vec3> ssaoKernel;
    std::vector<glm::vec3> ssaoNoise;
    SSAORenderer(int width, int height) : screenWidth(width), screenHeight(height)
    {
        setupGBuffer();
        setupSSAO();
        generateSSAOKernel();
        generateNoiseTexture();
        compileShaders();
    }

    void setupGBuffer()
    {
        glGenFramebuffers(1, &gBuffer);
        glBindFramebuffer(GL_FRAMEBUFFER, gBuffer);

        // Position texture
        glGenTextures(1, &gPosition);
        glBindTexture(GL_TEXTURE_2D, gPosition);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, screenWidth, screenHeight, 0, GL_RGBA, GL_FLOAT, NULL);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, gPosition, 0);

        // Normal texture
        glGenTextures(1, &gNormal);
        glBindTexture(GL_TEXTURE_2D, gNormal);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA16F, screenWidth, screenHeight, 0, GL_RGBA, GL_FLOAT, NULL);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT1, GL_TEXTURE_2D, gNormal, 0);

        // color + specular color buffer
        glGenTextures(1, &gAlbedo);
        glBindTexture(GL_TEXTURE_2D, gAlbedo);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, screenWidth, screenHeight, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT2, GL_TEXTURE_2D, gAlbedo, 0);

        GLenum attachments[3] = {GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1, GL_COLOR_ATTACHMENT2};
        glDrawBuffers(3, attachments);

        // Depth buffer
        GLuint rboDepth;
        glGenRenderbuffers(1, &rboDepth);
        glBindRenderbuffer(GL_RENDERBUFFER, rboDepth);
        glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, screenWidth, screenHeight);
        glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, rboDepth);

        if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
        {
            LogError("GBuffer incomplete!");
        }

        glBindFramebuffer(GL_FRAMEBUFFER, 0);
    }

    void setupSSAO()
    {
        // SSAO FBO
        glGenFramebuffers(1, &ssaoFBO);
    //    glGenFramebuffers(1, &ssaoBlurFBO);
        glBindFramebuffer(GL_FRAMEBUFFER, ssaoFBO);

        glGenTextures(1, &ssaoColorBuffer);
        glBindTexture(GL_TEXTURE_2D, ssaoColorBuffer);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RED, screenWidth, screenHeight, 0, GL_RED, GL_FLOAT, NULL);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, ssaoColorBuffer, 0);
        if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
            LogError("SSAO Framebuffer not complete!");

        // Blur FBO
        glBindFramebuffer(GL_FRAMEBUFFER, ssaoBlurFBO);

        glGenTextures(1, &ssaoColorBufferBlur);
        glBindTexture(GL_TEXTURE_2D, ssaoColorBufferBlur);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RED, screenWidth, screenHeight, 0, GL_RED, GL_FLOAT, NULL);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, ssaoColorBufferBlur, 0);
        if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
            LogError("SSAO Blur Framebuffer not complete!");
            
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
    }

    void generateSSAOKernel()
    {
        std::uniform_real_distribution<float> randomFloats(0.0, 1.0);
        std::default_random_engine generator;

        for (int i = 0; i < 64; ++i)
        {
            glm::vec3 sample(
                randomFloats(generator) * 2.0 - 1.0,
                randomFloats(generator) * 2.0 - 1.0,
                randomFloats(generator));
            sample= glm::normalize(sample);
            sample.x *= randomFloats(generator);
            sample.y *= randomFloats(generator);
            sample.z *= randomFloats(generator);

            float scale = float(i) / 64.0f;
            scale = lerp(0.1f, 1.0f, scale * scale);
            sample.x *= scale;
            sample.y *= scale;
            sample.z *= scale;

            ssaoKernel.push_back(sample);
        }
    }

    void generateNoiseTexture()
    {
        std::uniform_real_distribution<float> randomFloats(0.0, 1.0);
        std::default_random_engine generator;

        for (int i = 0; i < 16; i++)
        {
            glm::vec3 noise(
                randomFloats(generator) * 2.0 - 1.0,
                randomFloats(generator) * 2.0 - 1.0,
                0.0f);
            ssaoNoise.push_back(noise);
        }

        glGenTextures(1, &noiseTexture);
        glBindTexture(GL_TEXTURE_2D, noiseTexture);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB16F, 4, 4, 0, GL_RGB, GL_FLOAT, &ssaoNoise[0]);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    }

    void compileShaders()
    {

        gemetry = ShaderManager::Instance().Create("geometry", geometryVertexShader, geometryFragmentShader);
        gemetry->Bind();
        gemetry->SetUniform("gPosition", 0);
        gemetry->SetUniform("gNormal", 1);
        gemetry->SetUniform("gAlbedo", 2);
        gemetry->SetUniform("useTexture", 0);
        gemetry->SetUniform("materialColor", 1.0f, 1.0f, 1.0f);

        ssao = ShaderManager::Instance().Create("ssao", ssaoVertexShader, ssaoFragmentShader);
        ssao->Bind();
        ssao->SetUniform("gPosition", 0);
        ssao->SetUniform("gNormal", 1);
        ssao->SetUniform("texNoise", 2);

        // noiseScale = (screenWidth/4, screenHeight/4) para 4x4 noise tile
        ssao->SetUniform("noiseScale", float(screenWidth) / 4.0f, float(screenHeight) / 4.0f);
        // envia kernel
        for (int i = 0; i < 64; ++i)
        {
            std::string name = "samples[" + std::to_string(i) + "]";
            ssao->SetUniform(name.c_str(), ssaoKernel[i].x, ssaoKernel[i].y, ssaoKernel[i].z);
        }

        blur = ShaderManager::Instance().Create("blur", ssaoVertexShader, blurFragmentShader);
        blur->Bind();
        blur->SetUniform("ssaoInput", 0);

        lighting = ShaderManager::Instance().Create("lighting", ssaoVertexShader, lightingFragmentShader);
        lighting->Bind();
        lighting->SetUniform("gPosition", 0);
        lighting->SetUniform("gNormal", 1);
        lighting->SetUniform("gAlbedo", 2);
        lighting->SetUniform("ssao", 3);

       
    }

    void render()
    {
        // 1. Geometry Pass
        glBindFramebuffer(GL_FRAMEBUFFER, gBuffer);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        // Renderizar geometria...

        // 2. SSAO Pass
        glBindFramebuffer(GL_FRAMEBUFFER, ssaoFBO);
        glClear(GL_COLOR_BUFFER_BIT);
        quad.render();

        // 3. Blur Pass
        glBindFramebuffer(GL_FRAMEBUFFER, ssaoBlurFBO);
        glClear(GL_COLOR_BUFFER_BIT);
        quad.render();

        // 4. Lighting Pass
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        quad.render();
    }
};

int main()
{

    Device &device = Device::Instance();

    if (!device.Create(screenWidth, screenHeight, "Camera", true, 1))
    {
        return 1;
    }

    Driver &driver = Driver::Instance();
    driver.SetClearDepth(1.0f);
    driver.SetClearColor(0.2f, 0.3f, 0.3f, 1.0f);

    Texture *texture = TextureManager::Instance().Load("wall.jpg");
    // texture.SetGenerateMipmaps(true);

    texture->SetAnisotropy(8.0f);
    texture->SetMinFilter(FilterMode::LINEAR_MIPMAP);
    texture->SetMagFilter(FilterMode::LINEAR);

    Camera fpsCamera(CameraType::PERSPECTIVE, CameraMode::FIRST_PERSON);
    fpsCamera.SetPerspective(45.0f, (float)screenWidth / (float)screenHeight, 0.1f, 1000.0f);
    fpsCamera.SetPosition(glm::vec3(0, 5, 15));
    fpsCamera.SetTarget(glm::vec3(0, 0, 100));
    fpsCamera.SetMouseSensitivity(0.002f);
    fpsCamera.SetMoveSpeed(10.0f);

    Mesh *plane = MeshManager::Instance().CreateCube("palne",100);
    //Mesh *plane = MeshManager::Instance().CreatePlane("plane", 10, 10, 50, 50);
    Mesh *cube = MeshManager::Instance().CreateCube("cube");

    float lastX{0};
    float lastY{0};
    bool firstMouse{true};

    glm::vec3 cubePositions[] = {
        glm::vec3(0.0f, 0.0f, 0.0f),
        glm::vec3(2.0f, 5.0f, -15.0f),
        glm::vec3(-1.5f, -2.2f, -2.5f),
        glm::vec3(-3.8f, -2.0f, -12.3f),
        glm::vec3(2.4f, -0.4f, -3.5f),
        glm::vec3(-1.7f, 3.0f, -7.5f),
        glm::vec3(1.3f, -2.0f, -2.5f),
        glm::vec3(1.5f, 2.0f, -2.5f),
        glm::vec3(1.5f, 0.2f, -1.5f),
        glm::vec3(-1.3f, 1.0f, -1.5f)};

    SSAORenderer ssao(screenWidth, screenHeight);

    while (device.IsRunning())
    {

        const float frameTime = device.GetFrameTime();
        const float SPEED = 25.0f * frameTime;

        SDL_Event event;
        while (device.PollEvents(&event))
        {
            if (event.type == SDL_QUIT)
            {
                device.SetShouldClose(true);
                break;
            }
            else if (event.type == SDL_KEYDOWN)
            {
                if (event.key.keysym.sym == SDLK_ESCAPE)
                    device.SetShouldClose(true);
                break;
            }
            else if (event.type == SDL_WINDOWEVENT_RESIZED)
            {
                screenWidth = event.window.data1;
                screenHeight = event.window.data2;
                fpsCamera.SetPerspective(45.0f, (float)screenWidth / (float)screenHeight, 0.1f, 1000.0f);
                driver.SetViewPort(0, 0, screenWidth, screenHeight);
            }
        }

        int xposIn, yposIn;
        u32 IsMouseDown = SDL_GetMouseState(&xposIn, &yposIn);

        if (IsMouseDown & SDL_BUTTON(SDL_BUTTON_LEFT))
        {
            float xpos = static_cast<float>(xposIn);
            float ypos = static_cast<float>(yposIn);

            if (firstMouse)
            {
                lastX = xpos;
                lastY = ypos;
                firstMouse = false;
            }

            float xoffset = xpos - lastX;
            float yoffset = ypos - lastY;

            lastX = xpos;
            lastY = ypos;

            fpsCamera.MouseLook(xoffset, yoffset);
        }
        else
        {
            firstMouse = true;
        }

        const Uint8 *state = SDL_GetKeyboardState(NULL);

        if (state[SDL_SCANCODE_W])
            fpsCamera.MoveForward(SPEED);
        if (state[SDL_SCANCODE_S])
            fpsCamera.MoveForward(-SPEED);
        if (state[SDL_SCANCODE_A])
            fpsCamera.MoveRight(-SPEED);
        if (state[SDL_SCANCODE_D])
            fpsCamera.MoveRight(SPEED);

 
        driver.SetCulling(CullMode::None);

        driver.Clear(CLEAR_COLOR | CLEAR_DEPTH);

        glm::mat4 view = fpsCamera.GetViewMatrix();

        glm::mat4 projection = fpsCamera.GetProjectionMatrix();

        glm::vec3 cameraPos = fpsCamera.GetPosition();

        // === 1. GEOMETRY PASS ===
        glBindFramebuffer(GL_FRAMEBUFFER, ssao.gBuffer);
        glViewport(0, 0, screenWidth, screenHeight);
        glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        glEnable(GL_DEPTH_TEST);

        ssao.gemetry->Bind();
        ssao.gemetry->SetUniformMat4("uView", &view[0][0]);
        ssao.gemetry->SetUniformMat4("uProjection", &projection[0][0]);
        ssao.gemetry->SetUniform("useTexture", true);
        ssao.gemetry->SetTexture2D("diffuseTexture", texture->GetHandle(), 0);


        // Render plane
        glm::mat4 model= glm::mat4(1.0f);
        model = glm::translate(model, glm::vec3(0.0f, 0.0f, 0.0f));
        
        ssao.gemetry->SetUniformMat4("uModel",  &model[0][0]);
        plane->Render();

        // Render cubes
        for (int i = 0; i < 10; i++)
        {
            glm::mat4 model= glm::mat4(1.0f);
            model = glm::translate(model, cubePositions[i]);
            ssao.gemetry->SetUniformMat4("uModel",  &model[0][0]);
            cube->Render();
        }

        // === 2. SSAO PASS ===
        glBindFramebuffer(GL_FRAMEBUFFER, ssao.ssaoFBO);
        glViewport(0, 0, screenWidth, screenHeight);
        glClear(GL_COLOR_BUFFER_BIT);
        glDisable(GL_DEPTH_TEST);

        ssao.ssao->Bind();

        // Bind G-Buffer textures
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, ssao.gPosition);
        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, ssao.gNormal);
        glActiveTexture(GL_TEXTURE2);
        glBindTexture(GL_TEXTURE_2D, ssao.noiseTexture);

        for (int i = 0; i < 64; ++i)
        {
            std::string name = "samples[" + std::to_string(i) + "]";
            ssao.ssao->SetUniform(name.c_str(), ssao.ssaoKernel[i].x, ssao.ssaoKernel[i].y, ssao.ssaoKernel[i].z);
        }

        // Set projection matrix
        ssao.ssao->SetUniformMat4("projection",  &projection[0][0]);

        ssao.quad.render();

        // === 3. BLUR PASS ===
         glBindFramebuffer(GL_FRAMEBUFFER, ssao.ssaoBlurFBO);
         glClear(GL_COLOR_BUFFER_BIT);

        ssao.blur->Bind();
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, ssao.ssaoColorBuffer);

        ssao.quad.render();

        // === 4. LIGHTING PASS ===
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        glViewport(0, 0, screenWidth, screenHeight);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        ssao.lighting->Bind();

        // Bind all G-Buffer textures + SSAO
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, ssao.gPosition);
        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, ssao.gNormal);
        glActiveTexture(GL_TEXTURE2);
        glBindTexture(GL_TEXTURE_2D, ssao.gAlbedo);
        glActiveTexture(GL_TEXTURE3);
        glBindTexture(GL_TEXTURE_2D, ssao.ssaoColorBufferBlur);

        glm::vec3 lightPos = glm::vec3(2.0, 4.0, -2.0);

        glm::vec3 lightPosView =  view * glm::vec4(lightPos, 1.0);
        // Set light uniforms
        ssao.lighting->SetUniform("light.Position", lightPosView.x, lightPosView.y, lightPosView.z);
        ssao.lighting->SetUniform("light.Color", 2.0f, 2.0f, 2.7f);
        ssao.lighting->SetUniform("light.Linear", 0.09f);
        ssao.lighting->SetUniform("light.Quadratic", 0.032f);

        ssao.quad.render();

        device.Flip();
    }

    MeshManager::Instance().UnloadAll();
    ShaderManager::Instance().UnloadAll();
    TextureManager::Instance().UnloadAll();

    device.Close();

    return 0;
}
