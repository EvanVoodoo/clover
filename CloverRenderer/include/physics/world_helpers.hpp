#pragma once

#include "physics/world.hpp"
#include "physics/physics_components.hpp"
#include "physics/sensor_component.hpp"
#include <Box2D/types.h>

namespace clvr
{
	BoxCollider& CreateBoxCollider(World& world, Entity entity, float x, float y, CollisionFilters::CC category = CollisionFilters::CC::Default, b2BodyType bodyType = b2_staticBody);
	CircleCollider& CreateCircleCollider(World& world, Entity entity, float radius, CollisionFilters::CC category = CollisionFilters::CC::Default, b2BodyType bodyType = b2_staticBody);
	SensorComponent& CreateBoxSensor(World& world, Entity entity, float x, float y, CollisionFilters::CC category = CollisionFilters::CC::Default, b2BodyType bodyType = b2_staticBody);
	SensorComponent& CreateCircleSensor(World& world, Entity entity, float radius, CollisionFilters::CC category = CollisionFilters::CC::Default, b2BodyType bodyType = b2_staticBody);
	void EnableBody(World& world, Entity entity);
	void DisableBody(World& world, Entity entity);
}