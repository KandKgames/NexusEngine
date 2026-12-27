#include "physics/Physics.hpp"
#include "renderer/Geometry.hpp"
#include <Jolt/Jolt.h>
#include <Jolt/RegisterTypes.h>
#include <Jolt/Core/Factory.h>
#include <Jolt/Core/JobSystemSingleThreaded.h>
#include <Jolt/Core/TempAllocator.h>
#include <Jolt/Physics/PhysicsSystem.h>
#include <Jolt/Physics/Body/BodyCreationSettings.h>
#include <Jolt/Physics/Collision/Shape/BoxShape.h>
#include <Jolt/Physics/Collision/Shape/SphereShape.h>
#include <Jolt/Physics/Collision/Shape/CapsuleShape.h>
#include <Jolt/Physics/Collision/Shape/ConvexHullShape.h>
#include <Jolt/Physics/Collision/Shape/MeshShape.h>
#include <Jolt/Physics/Collision/RayCast.h>
#include <Jolt/Physics/Collision/CastResult.h>
#include <Jolt/Physics/Collision/ShapeCast.h>
#include <Jolt/Physics/Collision/CollisionCollectorImpl.h>
namespace nx {
namespace {
using namespace JPH;
struct Service {
    Service() {
        RegisterDefaultAllocator();
        Factory::sInstance = new Factory;
        RegisterTypes();
    }
    ~Service() {
        UnregisterTypes();
        delete Factory::sInstance;
        Factory::sInstance = nullptr;
    }
};
Vec3 j(vec3 v) { return {v.x, v.y, v.z}; }
vec3 g(Vec3 v) { return {v.GetX(), v.GetY(), v.GetZ()}; }
struct Backend final : Physics,
                       BroadPhaseLayerInterface,
                       ObjectVsBroadPhaseLayerFilter,
                       ObjectLayerPairFilter,
                       ContactListener {
    uint32_t GetNumBroadPhaseLayers() const override { return 2; }
    BroadPhaseLayer GetBroadPhaseLayer(ObjectLayer n) const override {
        return BroadPhaseLayer(uint8_t(n));
    }
#if defined(JPH_EXTERNAL_PROFILE) || defined(JPH_PROFILE_ENABLED)
    const char* GetBroadPhaseLayerName(BroadPhaseLayer) const override { return "Scene"; }
#endif
    bool ShouldCollide(ObjectLayer a, BroadPhaseLayer b) const override {
        return a || b.GetValue();
    }
    bool ShouldCollide(ObjectLayer a, ObjectLayer b) const override { return a || b; }
    void OnContactAdded(const Body& a, const Body& b, const ContactManifold&,
                        ContactSettings&) override {
        contacts.push_back(
            {Id(a.GetUserData()), Id(b.GetUserData()), a.IsSensor() || b.IsSensor()});
    }
    TempAllocatorImpl arena{16 << 20};
    JobSystemSingleThreaded jobs{2048};
    PhysicsSystem system;
    std::map<Id, BodyID> bodies;
    Geometry& geometry;
    explicit Backend(Scene& scene, Geometry& geo) : geometry(geo) {
        system.Init(8192, 0, 16384, 8192, *this, *this, *this);
        system.SetContactListener(this);
        system.SetGravity({0, scene.gravity, 0});
        for (auto& [id, n] : scene.nodes)
            if (n.body)
                add(scene, n);
    }
    void add(Scene& scene, Node& n) {
        if (bodies.size() >= 8192)
            return;
        auto m = scene.matrix(n.id);
        vec3 s = max(vec3(.01f), vec3(length(m[0]), length(m[1]), length(m[2])));
        auto rot = normalize(quat_cast(mat3(vec3(m[0]) / s.x, vec3(m[1]) / s.y, vec3(m[2]) / s.z)));
        RefConst<JPH::Shape> shape;
        if (n.shape == Sphere)
            shape = new SphereShape(s.x * .5f);
        else if (n.shape == Capsule) {
            float r = glm::min(s.x, s.y) * .25f;
            shape = new CapsuleShape(s.y * .5f - r, r);
        } else if (n.shape == Model) {
            auto& tris = geometry.load(n.asset).triangles;
            if (!tris.empty() && n.dynamic) {
                Array<Vec3> pts;
                for (auto& t : tris)
                    for (auto v : {t.a, t.b, t.c})
                        pts.push_back(j(v * s));
                auto result = ConvexHullShapeSettings(pts).Create();
                if (result.IsValid())
                    shape = result.Get();
            } else if (!tris.empty()) {
                TriangleList list;
                for (auto& t : tris)
                    list.emplace_back(j(t.a * s), j(t.b * s), j(t.c * s));
                auto result = MeshShapeSettings(list).Create();
                if (result.IsValid())
                    shape = result.Get();
            }
        }
        if (!shape)
            shape = new BoxShape(j(s * .5f), 0);
        BodyCreationSettings settings(shape, j(vec3(m[3])), Quat(rot.x, rot.y, rot.z, rot.w),
                                      n.dynamic ? EMotionType::Dynamic : EMotionType::Static,
                                      n.dynamic ? 1 : 0);
        settings.mUserData = n.id;
        settings.mIsSensor = n.trigger;
        settings.mLinearVelocity = j(n.velocity);
        if (n.shape == Capsule && n.dynamic)
            settings.mAllowedDOFs = EAllowedDOFs::TranslationX | EAllowedDOFs::TranslationY |
                                    EAllowedDOFs::TranslationZ;
        auto body = system.GetBodyInterface().CreateAndAddBody(
            settings, n.dynamic ? EActivation::Activate : EActivation::DontActivate);
        if (!body.IsInvalid())
            bodies[n.id] = body;
    }
    void step(Scene& scene, float dt) override {
        auto& bi = system.GetBodyInterface();
        for (auto& [id, n] : scene.nodes)
            if (n.body && !bodies.contains(id))
                add(scene, n);
        for (auto [id, b] : bodies)
            if (auto n = scene.find(id)) {
                if (n->dynamic) {
                    if (length(n->velocity - g(bi.GetLinearVelocity(b))) > .0001f)
                        bi.SetLinearVelocity(b, j(n->velocity));
                } else {
                    auto m = scene.matrix(id);
                    auto q = normalize(quat_cast(
                        mat3(normalize(vec3(m[0])), normalize(vec3(m[1])), normalize(vec3(m[2])))));
                    bi.SetPositionAndRotationWhenChanged(b, j(vec3(m[3])), Quat(q.x, q.y, q.z, q.w),
                                                         EActivation::DontActivate);
                }
            }
        contacts.clear();
        system.Update(dt, 1, &arena, &jobs);
        for (auto [id, b] : bodies)
            if (auto n = scene.find(id); n && n->dynamic) {
                auto q = bi.GetRotation(b);
                auto parent = inverse(scene.matrix(n->parent));
                n->position = parent * vec4(g(bi.GetPosition(b)), 1);
                n->velocity = g(bi.GetLinearVelocity(b));
                n->rotation = degrees(eulerAngles(normalize(
                    quat_cast(mat3(parent)) * quat(q.GetW(), q.GetX(), q.GetY(), q.GetZ()))));
            }
    }
    Id cast(vec3 origin, vec3 delta, float radius) override {
        auto& query = system.GetNarrowPhaseQuery();
        BodyID id;
        if (radius <= 0) {
            RayCastResult r;
            if (!query.CastRay(RRayCast(j(origin), j(delta)), r))
                return 0;
            id = r.mBodyID;
        } else {
            RefConst<JPH::Shape> shape = new SphereShape(radius);
            RShapeCast cast(shape, Vec3::sReplicate(1), RMat44::sTranslation(j(origin)), j(delta));
            ClosestHitCollisionCollector<CastShapeCollector> hits;
            query.CastShape(cast, ShapeCastSettings{}, RVec3::sZero(), hits);
            if (!hits.HadHit())
                return 0;
            id = hits.mHit.mBodyID2;
        }
        return Id(system.GetBodyInterface().GetUserData(id));
    }
    ~Backend() {
        auto& bi = system.GetBodyInterface();
        for (auto [id, b] : bodies) {
            bi.RemoveBody(b);
            bi.DestroyBody(b);
        }
    }
};
} // namespace
std::unique_ptr<Physics> Physics::create(Scene& s, Geometry& g) {
    static Service jolt;
    return std::make_unique<Backend>(s, g);
}
} // namespace nx
