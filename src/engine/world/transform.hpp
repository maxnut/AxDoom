#pragma once

#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtx/quaternion.hpp>
#include <glm/gtx/transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <vector>
#include <algorithm>

class Transform {
public:
    Transform()
        : m_position(0.0f), m_scale(1.0f), m_eulerAngles(0.0f), m_rotation(glm::quat_identity<float, glm::packed_highp>()), m_parent(nullptr) {}

    Transform(const Transform& other) {
        m_position = other.m_position;
        m_scale = other.m_scale;
        m_eulerAngles = other.m_eulerAngles;
        m_rotation = other.m_rotation;
        m_parent = other.m_parent;
        m_children = other.m_children;

        m_dirtyInternal = other.m_dirtyInternal;
    }

    glm::mat4 getLocalMatrix() {
        if(m_dirtyInternal) {
            glm::mat4 translation = glm::translate(m_position);
            glm::mat4 scaling = glm::scale(m_scale);
            glm::mat4 rotationMatrix = glm::toMat4(m_rotation);

            m_localMatrix = translation * rotationMatrix * scaling;
            m_dirtyInternal = false;
        }
        return m_localMatrix;
    }

    glm::mat4 getGlobalMatrix() {
        if (m_parent)
            return m_parent->getGlobalMatrix() * getLocalMatrix();
        return getLocalMatrix();
    }

    Transform& setEulerAngles(const glm::vec3& eulerAngles) {
        if(m_eulerAngles == eulerAngles) return *this;
        m_eulerAngles = eulerAngles;
        m_rotation = glm::quat(glm::radians(m_eulerAngles));
        setDirty();

        return *this;
    }

    glm::vec3 getEulerAngles() const {
        return m_eulerAngles;
    }

    void addChild(Transform* child) {
        child->m_parent = this;
        m_children.push_back(child);
    }

    void removeChild(Transform* child) {
        m_children.erase(std::remove(m_children.begin(), m_children.end(), child), m_children.end());
        child->m_parent = nullptr;
    }

    glm::vec3 getForwardVector() const {
        return glm::rotate(m_rotation, glm::vec3(0.0f, 0.0f, 1.0f));
    }

    glm::vec3 getUpVector() const {
        return glm::rotate(m_rotation, glm::vec3(0.0f, -1.0f, 0.0f));
    }

    glm::vec3 getRightVector() const {
        return glm::rotate(m_rotation, glm::vec3(1.0f, 0.0f, 0.0f));
    }

    glm::mat4 getViewMatrix() {
        return glm::inverse(getGlobalMatrix());
    }

    glm::vec3 getGlobalPosition() const {
        if (m_parent)
            return glm::vec3(m_parent->getGlobalMatrix() * glm::vec4(m_position, 1.0f));
        return m_position;
    }

    glm::vec3 getPosition() const {
        return m_position;
    }

    Transform& setPosition(const glm::vec3& position) {
        if(m_position == position) return *this;
        m_position = position;
        setDirty();

        return *this;
    }

    glm::vec3 getScale() const {
        return m_scale;
    }

    Transform& setScale(const glm::vec3& scale) {
        if(m_scale == scale) return *this;
        m_scale = scale;
        setDirty();

        return *this;
    }

    glm::quat getRotation() const {
        return m_rotation;
    }

    Transform& setRotation(const glm::quat& rotation) {
        if(m_rotation == rotation) return *this;
        
        m_rotation = rotation;
        m_eulerAngles = glm::degrees(glm::eulerAngles(m_rotation));
        setDirty();

        return *this;
    }

    void setDirty() {
        m_dirtyInternal = true;

        for(auto child : m_children)
            child->setDirty();
    }

private:
    Transform* m_parent;
    std::vector<Transform*> m_children;

    glm::mat4 m_localMatrix;

    glm::vec3 m_position = glm::vec3(0.0f);
    glm::vec3 m_scale = glm::vec3(1.0f);
    glm::vec3 m_eulerAngles = glm::vec3(0.0f);
    glm::quat m_rotation = glm::quat(0.0f, 0.0f, 0.0f, 1.0f);

    bool m_dirtyInternal = true;

friend class Scene;
};