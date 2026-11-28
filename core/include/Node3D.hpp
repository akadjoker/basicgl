#pragma once
#include "Config.hpp"

#include <vector>
#define GLM_ENABLE_EXPERIMENTAL 
#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtx/quaternion.hpp>


class Mesh;
class Shader;

enum class RenderType : u8
{
    Solid = 0,
    Terrain,
    Trasparent,
    Special,
    Mirror,
    Water,
    Sky,
    Light
};


class Node3D
{

protected:
    RenderType m_renderType;    
    Node3D* parent;
public:
    Node3D();

    glm::vec3 position;
    glm::quat rotation;
    glm::vec3 scale;


    virtual void Ready() {}
    virtual void Update(float deltaTime) {}
    virtual void Render(Shader * shader) { (void)shader;}

    void SetParent(Node3D* newParent);
    glm::mat4 GetLocalMatrix() const;
    glm::mat4 GetWorldMatrix() const;
    glm::vec3 GetForward() const;
    glm::vec3 GetRight() const;
    glm::vec3 GetUp() const;

    RenderType getRenderType() const { return m_renderType; };
    void setRenderType(RenderType renderType) {m_renderType=renderType;};
};


class MeshNode : public Node3D
{
    private:
    Mesh *m_mesh;
    public:
        MeshNode(Mesh *mesh);
        virtual void Render(Shader *shader) override;

};