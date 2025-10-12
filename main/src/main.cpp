

#include "Core.hpp"
 

int screenWidth = 1024;
int screenHeight = 768;



const char *vertexShaderSource = "#version 330 core\n"
    "layout (location = 0) in vec3 aPos;\n"
    "void main()\n"
    "{\n"
    "   gl_Position = vec4(aPos.x, aPos.y, aPos.z, 1.0);\n"
    "}\0";
const char *fragmentShaderSource = "#version 330 core\n"
    "out vec4 FragColor;\n"
    "void main()\n"
    "{\n"
    "   FragColor = vec4(1.0f, 0.5f, 0.2f, 1.0f);\n"
    "}\n\0";

 
int main()
{

    Device &device = Device::Instance();

    if (!device.Create(screenWidth, screenHeight, "Game", true))
    {
        return 1;
    }


    Shader shader;
    shader.Create(vertexShaderSource, fragmentShaderSource);


    // set up vertex data (and buffer(s)) and configure vertex attributes
    // ------------------------------------------------------------------
    float vertices[] = {
         0.5f,  0.5f, 0.0f,  // top right
         0.5f, -0.5f, 0.0f,  // bottom right
        -0.5f, -0.5f, 0.0f,  // bottom left
        -0.5f,  0.5f, 0.0f   // top left 
    };
    unsigned short indices[] = {  // note that we start from 0!
        0, 1, 3,  // first Triangle
        1, 2, 3   // second Triangle
    };


    VertexArray vao;

    VertexBuffer* vb = vao.AddVertexBuffer(sizeof(float) * 3, 6, false);
    vb->SetData(vertices);

    auto* decl = vao.GetVertexDeclaration();
    decl->AddElement(0, 0, VET_FLOAT3, VES_POSITION);
    

    IndexBuffer* ib = vao.CreateIndexBuffer(6, false, true);
    ib->SetData(indices);




    while (device.IsRunning())
    {
        SDL_Event event;
        while (device.PollEvents(&event))
        {
            if (event.type == SDL_QUIT)
            {
                device.SetShouldClose(true);
                break;
            }
            if (event.type == SDL_KEYDOWN && event.key.keysym.sym == SDLK_ESCAPE)
            {
                device.SetShouldClose(true);
                break;
            }
        }

        glClearColor(0.2f, 0.3f, 0.3f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);


        shader.Bind();


        vao.Render(PT_TRIANGLES,6);


        device.Flip();
    }


    shader.Release();

    vao.Release(); 

    device.Close();

    return 0;
}
