"""Posing the universal rig by what matters in a fight: where the hands are and where the weapon points.

    from pose_tools import Poser
    p = Poser(armature)
    p.reach("r", (-0.35, -0.10, 0.95), elbow=(-0.6, 0.6, 1.0))  # Hand to a point, elbow toward another
    p.aim("r", (0.0, 0.8, -0.5))                                  # The blade along a direction

World axes (Blender): front = -Y, up = +Z, the character's left = +X. The game attaches a weapon to hand_r / hand_l
with its blade along the hand's +Z, gripped at GRIP (rightGrip / leftGrip, src/app/core/App.h).
"""
import math

import bpy
from mathutils import Matrix, Quaternion, Vector

GRIP = {"r": Vector((-0.03, 0.08, 0.0)), "l": Vector((0.03, 0.08, 0.0))}


class Poser:
    def __init__(self, armature):
        self.arm = armature
        self.bones = armature.pose.bones

    def _matrix(self, bone):
        return self.arm.matrix_world @ self.bones[bone].matrix

    def head(self, bone):
        return self._matrix(bone).translation.copy()

    def rotate(self, bone, rotation):
        """Turns a bone by a world-space rotation about its own head (children follow)."""
        pb = self.bones[bone]
        world = self._matrix(bone).to_quaternion()
        pb.rotation_quaternion = pb.rotation_quaternion @ (world.inverted() @ rotation @ world)
        bpy.context.view_layer.update()

    def rotation(self, bone):
        return self._matrix(bone).to_quaternion()

    def turn_to(self, bone, rotation):
        """Gives a bone this world-space rotation."""
        self.rotate(bone, rotation @ self.rotation(bone).inverted())

    def shift(self, bone, offset):
        """Moves a bone (the pelvis) by a world-space offset."""
        pb = self.bones[bone]
        at = pb.matrix.copy()
        at.translation += self.arm.matrix_world.to_3x3().inverted() @ Vector(offset)
        pb.matrix = at
        bpy.context.view_layer.update()

    def reach(self, side, target, elbow):
        """The wrist to `target`, the elbow on the side of the point `elbow`."""
        self.limb((f"upperarm_{side}", f"lowerarm_{side}", f"hand_{side}"), target, elbow)

    def limb(self, chain, target, elbow):
        """Two-bone IK: the end of a (upper, lower, end) chain to `target`, bent toward the point `elbow`."""
        upper, lower, hand = chain
        target, pole = Vector(target), Vector(elbow)
        a, b, c = self.head(upper), self.head(lower), self.head(hand)
        l1, l2 = (b - a).length, (c - b).length
        to = target - a
        d = min(max(to.length, abs(l1 - l2) + 0.01), l1 + l2 - 0.005)
        axis = to.normalized()
        side_dir = (pole - a) - axis * (pole - a).dot(axis)
        side_dir.normalize()
        along = (l1 * l1 + d * d - l2 * l2) / (2 * d)
        knee = a + axis * along + side_dir * math.sqrt(max(l1 * l1 - along * along, 0.0))
        self.rotate(upper, (b - a).rotation_difference(knee - a))
        b, c = self.head(lower), self.head(hand)
        self.rotate(lower, (c - b).rotation_difference(a + axis * d - b))

    def blade(self, side):
        """The weapon's (grip, direction) in the world."""
        m = self._matrix(f"hand_{side}")
        return m @ GRIP[side], (m.to_3x3() @ Vector((0, 0, 1))).normalized()

    def aim(self, side, direction, roll=0.0):
        """Turns the hand so the blade points along `direction`; `roll` (degrees) then turns it about itself."""
        direction = Vector(direction).normalized()
        self.rotate(f"hand_{side}", self.blade(side)[1].rotation_difference(direction))
        if roll:
            self.rotate(f"hand_{side}", Quaternion(direction, math.radians(roll)))

    def clearance(self, side, length, back=0.0):
        """How close the weapon (from `back` behind the grip to `length` ahead) comes to the head's centre."""
        grip, direction = self.blade(side)
        head = self.head("Head") + Vector((0, 0, 0.10))
        k = min(max((head - grip).dot(direction), -back), length)
        return (grip + direction * k - head).length
