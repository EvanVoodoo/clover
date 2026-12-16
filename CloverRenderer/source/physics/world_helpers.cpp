#include "physics/world_helpers.hpp"
#include "physics/world.hpp"
#include "physics/physics_components.hpp"
#include "physics/sensor_component.hpp"
#include <core/engine.hpp>
#include <core/ecs.hpp>

namespace clvr
{
	BoxCollider& CreateBoxCollider(World& world, Entity entity, float x, float y, CollisionFilters::CC category, b2BodyType bodyType)
	{
		auto ecs = Engine.GetECS();
		auto& reg = ecs->GetRegistry();

		// if rigidbody doesn't exist, create it
		RigidBody* rb = nullptr;

		rb = reg.try_get<RigidBody>(entity);

		if (!rb) {
			rb = &ecs->CreateComponent<RigidBody>(entity);
			rb->bodyType = bodyType;
		}

		auto& box = ecs->CreateComponent<BoxCollider>(entity);
		box.halfExtents = b2Vec2(x, y); // Default half extents
		box.category = category; // Set the collision category
		box.isSensor = false; // Not a sensor

		PhysicsMaterial material = PhysicsMaterial{};
		material.density = 1.0f;
		material.friction = 0.0f;
		material.restitution = 0.0f; 
		material.enableSensorEvents = true;
		material.enableContactEvents = false; 
		material.enableHitEvents = false;

		box.material = material;

		b2ShapeDef boxShapeDef;
		world.CreateShape(box.material, true, boxShapeDef);

		return box;
	}
	CircleCollider& CreateCircleCollider(World& world, Entity entity, float radius, CollisionFilters::CC category, b2BodyType bodyType)
	{
		auto ecs = Engine.GetECS();
		auto& reg = ecs->GetRegistry();

		// if rigidbody doesn't exist, create it
		RigidBody* rb = nullptr;

		rb = reg.try_get<RigidBody>(entity);

		if (!rb) {
			rb = &ecs->CreateComponent<RigidBody>(entity);
			rb->bodyType = bodyType;
		}

		auto& circle = ecs->CreateComponent<CircleCollider>(entity);
		circle.radius = radius; // Default half extents
		circle.category = category; // Set the collision category
		circle.isSensor = false; // Not a sensor

		PhysicsMaterial material = PhysicsMaterial{};
		material.density = 1.0f; 
		material.friction = 0.0f;
		material.restitution = 0.0f;
		material.enableSensorEvents = true;
		material.enableContactEvents = false;
		material.enableHitEvents = false;

		circle.material = material;

		b2ShapeDef circleShapeDef;
		world.CreateShape(circle.material, true, circleShapeDef);

		return circle;
	}
	SensorComponent& CreateBoxSensor(World& world, Entity entity, float x, float y, CollisionFilters::CC category, b2BodyType bodyType)
	{
		auto ecs = Engine.GetECS();
		auto& reg = ecs->GetRegistry();

		// if rigidbody doesn't exist, create it
		RigidBody* rb = nullptr;

		rb = reg.try_get<RigidBody>(entity);

		if (!rb) {
			rb = &ecs->CreateComponent<RigidBody>(entity);
			rb->bodyType = bodyType;
		}
		
		auto& box = ecs->CreateComponent<BoxCollider>(entity);
		box.halfExtents = b2Vec2(x, y); // Default half extents
		box.isSensor = true; // Mark as sensor
		box.category = category; // Set the collision category

		PhysicsMaterial material = PhysicsMaterial{};
		material.density = 0.0f; // Sensors typically have no density
		material.friction = 0.0f; // No friction for sensors
		material.restitution = 0.0f; // No restitution for sensors
		material.enableSensorEvents = true; // Enable sensor events
		material.enableContactEvents = false; // No contact events for sensors
		material.enableHitEvents = false; // No hit events for sensors
		
		box.material = material;

		b2ShapeDef boxShapeDef;
		world.CreateShape(box.material, true, boxShapeDef);

		return ecs->CreateComponent<SensorComponent>(entity);
	}

	SensorComponent& CreateCircleSensor(World& world, Entity entity, float radius, CollisionFilters::CC category, b2BodyType bodyType)
	{
		auto ecs = Engine.GetECS();
		auto& reg = ecs->GetRegistry();

		// if rigidbody doesn't exist, create it
		RigidBody* rb = nullptr;

		rb = reg.try_get<RigidBody>(entity);

		if (!rb) {
			rb = &ecs->CreateComponent<RigidBody>(entity);
			rb->bodyType = bodyType; // Default to static body
		}

		auto& circle = ecs->CreateComponent<CircleCollider>(entity);
		circle.radius = radius; // Default half extents
		circle.isSensor = true; // Mark as sensor
		circle.category = category; // Set the collision category

		PhysicsMaterial material = PhysicsMaterial{};
		material.density = 0.0f; // Sensors typically have no density
		material.friction = 0.0f; // No friction for sensors
		material.restitution = 0.0f; // No restitution for sensors
		material.enableSensorEvents = true; // Enable sensor events
		material.enableContactEvents = false; // No contact events for sensors
		material.enableHitEvents = false; // No hit events for sensors

		circle.material = material;

		b2ShapeDef circleShapeDef;
		world.CreateShape(circle.material, true, circleShapeDef);

		return ecs->CreateComponent<SensorComponent>(entity);
	}
	void EnableBody(World& world, Entity entity)
	{
		auto ecs = Engine.GetECS();
		auto& reg = ecs->GetRegistry();
		if (auto* rb = reg.try_get<RigidBody>(entity))
		{
			if (b2Body_IsValid(rb->bodyId))
			{
				b2Body_Enable(rb->bodyId);
			}
		}
	}
	void DisableBody(World& world, Entity entity)
	{
		auto ecs = Engine.GetECS();
		auto& reg = ecs->GetRegistry();
		if (auto* rb = reg.try_get<RigidBody>(entity))
		{
			if (b2Body_IsValid(rb->bodyId))
			{
				b2Body_Disable(rb->bodyId);
			}
		}
	}
}