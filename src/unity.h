// Engine calls used by the mod, resolved through the internal call table.
#pragma once
#include "il2cpp.h"

#define UNITY_ICALLS(X) \
    X(void*, go_transform, "UnityEngine.GameObject::get_transform()", (void* go)) \
    X(void*, comp_go, "UnityEngine.Component::get_gameObject()", (void* c)) \
    X(void*, tr_child, "UnityEngine.Transform::GetChild(System.Int32)", (void* t, int i)) \
    X(int, tr_count, "UnityEngine.Transform::get_childCount()", (void* t)) \
    X(void*, tr_parent, "UnityEngine.Transform::GetParent()", (void* t)) \
    X(void, tr_setParent, "UnityEngine.Transform::SetParent(UnityEngine.Transform,System.Boolean)", (void* t, void* p, bool stays)) \
    X(void, tr_getPos, "UnityEngine.Transform::get_localPosition_Injected(UnityEngine.Vector3&)", (void* t, Vec3*)) \
    X(void, tr_setPos, "UnityEngine.Transform::set_localPosition_Injected(UnityEngine.Vector3&)", (void* t, const Vec3*)) \
    X(void, tr_getScale, "UnityEngine.Transform::get_localScale_Injected(UnityEngine.Vector3&)", (void* t, Vec3*)) \
    X(void, tr_setScale, "UnityEngine.Transform::set_localScale_Injected(UnityEngine.Vector3&)", (void* t, const Vec3*)) \
    X(void*, obj_name, "UnityEngine.Object::GetName(UnityEngine.Object)", (void* o)) \
    X(void, obj_setName, "UnityEngine.Object::SetName(UnityEngine.Object,System.String)", (void* o, void* s)) \
    X(void, obj_destroy, "UnityEngine.Object::Destroy(UnityEngine.Object,System.Single)", (void* o, float delay)) \
    X(void, obj_destroyNow, "UnityEngine.Object::DestroyImmediate(UnityEngine.Object,System.Boolean)", (void* o, bool assets)) \
    X(void*, obj_clone, "UnityEngine.Object::Internal_CloneSingleWithParent(UnityEngine.Object,UnityEngine.Transform,System.Boolean)", (void* o, void* parent, bool stays)) \
    X(void, go_setActive, "UnityEngine.GameObject::SetActive(System.Boolean)", (void* go, bool on)) \
    X(bool, go_active, "UnityEngine.GameObject::get_activeSelf()", (void* go)) \
    X(bool, go_activeAll, "UnityEngine.GameObject::get_activeInHierarchy()", (void* go)) \
    X(void*, go_components, "UnityEngine.GameObject::GetComponentsInternal(System.Type,System.Boolean,System.Boolean,System.Boolean,System.Boolean,System.Object)", \
      (void* go, void* type, bool asArray, bool recursive, bool inactive, bool reverse, void* list)) \
    X(void, tr_getRot, "UnityEngine.Transform::get_localRotation_Injected(UnityEngine.Quaternion&)", (void* t, Quat*)) \
    X(void, tr_setRot, "UnityEngine.Transform::set_localRotation_Injected(UnityEngine.Quaternion&)", (void* t, const Quat*)) \
    X(void*, obj_cloneSingle, "UnityEngine.Object::Internal_CloneSingle(UnityEngine.Object)", (void* o)) \
    X(void, obj_dontDestroy, "UnityEngine.Object::DontDestroyOnLoad(UnityEngine.Object)", (void* o)) \
    X(void, obj_setHideFlags, "UnityEngine.Object::set_hideFlags(UnityEngine.HideFlags)", (void* o, int flags)) \
    X(void, go_create, "UnityEngine.GameObject::Internal_CreateGameObject(UnityEngine.GameObject,System.String)", (void* self, void* name)) \
    X(void*, go_addComponent, "UnityEngine.GameObject::Internal_AddComponentWithType(System.Type)", (void* go, void* type)) \
    X(int, go_getLayer, "UnityEngine.GameObject::get_layer()", (void* go)) \
    X(void, go_setLayer, "UnityEngine.GameObject::set_layer(System.Int32)", (void* go, int layer)) \
    X(void, mf_setMesh, "UnityEngine.MeshFilter::set_sharedMesh(UnityEngine.Mesh)", (void* filter, void* mesh)) \
    X(void*, mf_mesh, "UnityEngine.MeshFilter::get_sharedMesh()", (void* filter)) \
    X(void*, rend_material, "UnityEngine.Renderer::GetSharedMaterial()", (void* r)) \
    X(void, rend_setMaterial, "UnityEngine.Renderer::SetMaterial(UnityEngine.Material)", (void* r, void* material)) \
    X(void, rend_setShadows, "UnityEngine.Renderer::set_shadowCastingMode(UnityEngine.Rendering.ShadowCastingMode)", (void* r, int mode)) \
    X(void, rend_setReceive, "UnityEngine.Renderer::set_receiveShadows(System.Boolean)", (void* r, bool on)) \
    X(void, mat_create, "UnityEngine.Material::CreateWithShader(UnityEngine.Material,UnityEngine.Shader)", (void* self, void* shader)) \
    X(void, mat_setQueue, "UnityEngine.Material::set_renderQueue(System.Int32)", (void* m, int queue)) \
    X(void, mat_setFloat, "UnityEngine.Material::SetFloatImpl(System.Int32,System.Single)", (void* m, int id, float v)) \
    X(void, mat_setColor, "UnityEngine.Material::SetColorImpl_Injected(System.Int32,UnityEngine.Color&)", (void* m, int id, const Color* v)) \
    X(int, shader_id, "UnityEngine.Shader::PropertyToID(System.String)", (void* name)) \
    X(void*, shader_find, "UnityEngine.ResourcesAPIInternal::FindShaderByName(System.String)", (void* name)) \
    X(void, mesh_create, "UnityEngine.Mesh::Internal_Create(UnityEngine.Mesh)", (void* self)) \
    X(void*, mesh_read, "UnityEngine.Mesh::GetAllocArrayFromChannelImpl(UnityEngine.Rendering.VertexAttribute,UnityEngine.Rendering.VertexAttributeFormat,System.Int32)", (void* m, int channel, int format, int dim)) \
    X(void, mesh_channel, "UnityEngine.Mesh::SetArrayForChannelImpl(UnityEngine.Rendering.VertexAttribute,UnityEngine.Rendering.VertexAttributeFormat,System.Int32,System.Array,System.Int32,System.Int32,System.Int32,UnityEngine.Rendering.MeshUpdateFlags)", \
      (void* m, int channel, int format, int dim, void* values, int size, int start, int count, int flags)) \
    X(void, mesh_indices, "UnityEngine.Mesh::SetIndicesImpl(System.Int32,UnityEngine.MeshTopology,UnityEngine.Rendering.IndexFormat,System.Array,System.Int32,System.Int32,System.Boolean,System.Int32)", \
      (void* m, int submesh, int topology, int format, void* indices, int start, int size, bool bounds, int baseVertex)) \
    X(bool, tex_create, "UnityEngine.Texture2D::Internal_CreateImpl(UnityEngine.Texture2D,System.Int32,System.Int32,System.Int32,UnityEngine.Experimental.Rendering.GraphicsFormat,UnityEngine.TextureColorSpace,UnityEngine.Experimental.Rendering.TextureCreationFlags,System.IntPtr,System.String)", \
      (void* self, int w, int h, int mips, int format, int colorSpace, int flags, void* native, void* mipGroup)) \
    X(bool, tex_load, "UnityEngine.ImageConversion::LoadImage(UnityEngine.Texture2D,System.Byte[],System.Boolean)", (void* tex, void* bytes, bool noRead)) \
    X(void, box_setCenter, "UnityEngine.BoxCollider::set_center_Injected(UnityEngine.Vector3&)", (void* c, const Vec3*)) \
    X(void, box_setSize, "UnityEngine.BoxCollider::set_size_Injected(UnityEngine.Vector3&)", (void* c, const Vec3*)) \
    X(void, sphere_setCenter, "UnityEngine.SphereCollider::set_center_Injected(UnityEngine.Vector3&)", (void* c, const Vec3*)) \
    X(void, sphere_setRadius, "UnityEngine.SphereCollider::set_radius(System.Single)", (void* c, float r)) \
    X(void, rend_bounds, "UnityEngine.Renderer::get_bounds_Injected(UnityEngine.Bounds&)", (void* r, Vec3* centerAndExtents)) \
    X(void, tr_worldPos, "UnityEngine.Transform::get_position_Injected(UnityEngine.Vector3&)", (void* t, Vec3*)) \
    X(void, tr_worldRot, "UnityEngine.Transform::get_rotation_Injected(UnityEngine.Quaternion&)", (void* t, Quat*)) \
    X(void, tr_setWorldPos, "UnityEngine.Transform::set_position_Injected(UnityEngine.Vector3&)", (void* t, const Vec3*)) \
    X(void, tr_setWorldRot, "UnityEngine.Transform::set_rotation_Injected(UnityEngine.Quaternion&)", (void* t, const Quat*)) \
    X(void, tr_toWorld, "UnityEngine.Transform::TransformPoint_Injected(UnityEngine.Vector3&,UnityEngine.Vector3&)", (void* t, const Vec3*, Vec3*)) \
    X(void, tr_toLocal, "UnityEngine.Transform::InverseTransformPoint_Injected(UnityEngine.Vector3&,UnityEngine.Vector3&)", (void* t, const Vec3*, Vec3*)) \
    X(void, tr_dirToWorld, "UnityEngine.Transform::TransformDirection_Injected(UnityEngine.Vector3&,UnityEngine.Vector3&)", (void* t, const Vec3*, Vec3*)) \
    X(void, tr_dirToLocal, "UnityEngine.Transform::InverseTransformDirection_Injected(UnityEngine.Vector3&,UnityEngine.Vector3&)", (void* t, const Vec3*, Vec3*)) \
    X(void, rect_setSize, "UnityEngine.RectTransform::set_sizeDelta_Injected(UnityEngine.Vector2&)", (void* t, const Vec2*)) \
    X(void, rect_getSize, "UnityEngine.RectTransform::get_sizeDelta_Injected(UnityEngine.Vector2&)", (void* t, Vec2*)) \
    X(void*, tr_root, "UnityEngine.Transform::GetRoot()", (void* t)) \
    X(void, mesh_clear, "UnityEngine.Mesh::ClearImpl(System.Boolean)", (void* m, bool keepLayout)) \
    X(void, cam_toScreen, "UnityEngine.Camera::WorldToScreenPoint_Injected(UnityEngine.Vector3&,UnityEngine.Camera/MonoOrStereoscopicEye,UnityEngine.Vector3&)", (void* c, const Vec3*, int eye, Vec3*)) \
    X(int, cam_width, "UnityEngine.Camera::get_pixelWidth()", (void* c)) \
    X(int, cam_height, "UnityEngine.Camera::get_pixelHeight()", (void* c)) \
    X(float, rb_mass, "UnityEngine.Rigidbody::get_mass()", (void* b)) \
    X(void, rb_centre, "UnityEngine.Rigidbody::get_worldCenterOfMass_Injected(UnityEngine.Vector3&)", (void* b, Vec3*)) \
    X(bool, rb_kinematic, "UnityEngine.Rigidbody::get_isKinematic()", (void* b)) \
    X(void, body_setMaxSpeed, "UnityEngine.ArticulationBody::set_maxLinearVelocity(System.Single)", (void* b, float v)) \
    X(void*, joint_body, "UnityEngine.Joint::get_connectedBody()", (void* j)) \
    X(void, phys_gravity, "UnityEngine.Physics::get_gravity_Injected(UnityEngine.Vector3&)", (Vec3*)) \
    X(void, phys_sync, "UnityEngine.Physics::SyncTransforms()", ()) \
    X(void, phys_scene, "UnityEngine.Physics::get_defaultPhysicsScene_Injected(UnityEngine.PhysicsScene&)", (int* scene)) \
    X(int, phys_overlapBox, "UnityEngine.PhysicsScene::OverlapBoxNonAlloc_Internal_Injected(UnityEngine.PhysicsScene&,UnityEngine.Vector3&,UnityEngine.Vector3&,UnityEngine.Collider[],UnityEngine.Quaternion&,System.Int32,UnityEngine.QueryTriggerInteraction)", \
      (const int* scene, const Vec3* centre, const Vec3* half, void* results, const Quat* rot, int mask, int triggers)) \
    X(bool, phys_penetration, "UnityEngine.Physics::Query_ComputePenetration_Injected(UnityEngine.Collider,UnityEngine.Vector3&,UnityEngine.Quaternion&,UnityEngine.Collider,UnityEngine.Vector3&,UnityEngine.Quaternion&,UnityEngine.Vector3&,System.Single&)", \
      (void* a, const Vec3*, const Quat*, void* b, const Vec3*, const Quat*, Vec3* dir, float* dist)) \
    X(void, col_bounds, "UnityEngine.Collider::get_bounds_Injected(UnityEngine.Bounds&)", (void* c, Vec3* centerAndExtents)) \
    X(bool, col_enabled, "UnityEngine.Collider::get_enabled()", (void* c)) \
    X(bool, col_trigger, "UnityEngine.Collider::get_isTrigger()", (void* c)) \
    X(void, box_size, "UnityEngine.BoxCollider::get_size_Injected(UnityEngine.Vector3&)", (void* c, Vec3*)) \
    X(void, box_centre, "UnityEngine.BoxCollider::get_center_Injected(UnityEngine.Vector3&)", (void* c, Vec3*)) \
    X(void, sphere_centre, "UnityEngine.SphereCollider::get_center_Injected(UnityEngine.Vector3&)", (void* c, Vec3*)) \
    X(float, sphere_radius, "UnityEngine.SphereCollider::get_radius()", (void* c)) \
    X(void, capsule_centre, "UnityEngine.CapsuleCollider::get_center_Injected(UnityEngine.Vector3&)", (void* c, Vec3*)) \
    X(float, capsule_radius, "UnityEngine.CapsuleCollider::get_radius()", (void* c)) \
    X(float, capsule_height, "UnityEngine.CapsuleCollider::get_height()", (void* c)) \
    X(int, capsule_axis, "UnityEngine.CapsuleCollider::get_direction()", (void* c)) \
    X(void*, col_body, "UnityEngine.Collider::get_attachedRigidbody()", (void* c))

namespace unity {
#define X(ret, name, sig, args) extern ret (*name) args;
UNITY_ICALLS(X)
#undef X
bool bind();
void* componentOf(void* go, Il2CppClass* klass);      // first component of that class or null
void* findChild(void* go, const char* path);          // GameObject by "A/B/C" path
void utf8(void* managedString, char* out, int cap);
inline bool alive(void* o) { return o && fld<void*>(o, 0x10); }
}
