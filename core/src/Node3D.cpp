#include "pch.h"
#include "Node3D.hpp"
#include "Mesh.hpp"
#include "Shader.hpp"

Node3D::Node3D()

    : parent(nullptr),
        position(0), 
      rotation(glm::quat_identity<float, glm::qualifier::defaultp>()),
      scale(1)
{
}

void Node3D::SetParent(Node3D* newParent)
{
    
    parent = newParent;

   
}

 

glm::mat4 Node3D::GetLocalMatrix() const
{
    glm::mat4 T = glm::translate(glm::mat4(1.0f), position);
    glm::mat4 R = glm::toMat4(rotation);
    glm::mat4 S = glm::scale(glm::mat4(1.0f), scale);

    return T * R * S;
}

glm::mat4 Node3D::GetWorldMatrix() const
{
    if (parent)
        return parent->GetWorldMatrix() * GetLocalMatrix();

    return GetLocalMatrix();
}
 
glm::vec3 Node3D::GetForward() const
{
    return rotation * glm::vec3(0, 0, -1);
}

glm::vec3 Node3D::GetRight() const
{
    return rotation * glm::vec3(1, 0, 0);
}

glm::vec3 Node3D::GetUp() const
{
    return rotation * glm::vec3(0, 1, 0);
}

MeshNode::MeshNode(Mesh *mesh)
{
    m_mesh=mesh;
}

void MeshNode::Render(Shader *shader)
{
     const glm::mat4 model = GetWorldMatrix();
     shader->SetUniformMat4("model", &model[0][0]);
     m_mesh->Render();
}
