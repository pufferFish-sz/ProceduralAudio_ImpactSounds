using UnityEngine;
using UnityEngine.InputSystem;

namespace ProcAudio
{
    /// <summary>
    /// Pick up, carry, slide and throw rigidbodies.
    ///   Left click   pick up / let go
    ///   Right click  throw (while holding)
    ///   Mouse wheel  hold distance
    /// The held object follows the crosshair by velocity, so it still collides.
    /// Aim at the floor (or a table) while holding and the object is pressed onto
    /// it: move the mouse and it slides there (a held object sends Held = 1: a held
    /// ball slides instead of rolling). A held BALL is pressed gently: it comes down
    /// quickly, touches at ~0.1 m/s and then carries about its own weight, with no
    /// bounce, so brushing it over a surface slides instead of bouncing (impacts).
    /// A held object keeps the orientation it was picked up with (keepOrientation):
    /// it moves with the crosshair without turning, so sliding it does not wobble.
    /// </summary>
    public class ObjectGrabber : MonoBehaviour
    {
        public Camera cam;
        public Collider playerCollider;
        public float reach = 3.5f;
        public float minHold = 0.6f, maxHold = 3f;
        public float holdDistance = 1.6f;
        public float maxCarryMass = 25f;
        public float throwSpeed = 9f;
        [Tooltip("How far into a surface under the crosshair the object is pressed (m)")]
        public float pressDepth = 0.015f;
        [Tooltip("On pick-up the hold point starts this much (m) closer than where you clicked, so " +
                 "the object comes up off the surface instead of being pressed into it and dragged")]
        public float pickUpLift = 0.25f;
        [Tooltip("Position gain: fraction of the gap closed per physics step")]
        public float follow = 0.5f;
        public float maxSpeed = 10f;
        [Tooltip("Let go when the object stays this far (m) from where it is held for jamTime: it is " +
                 "wedged in geometry (under a table, between legs) and the hold keeps forcing it in")]
        public float jamDistance = 0.3f;
        public float jamTime = 0.5f;
        public LayerMask mask = ~0;

        [Header("Pressing a held ball")]
        [Tooltip("A held ball pressed onto a surface pushes into it with this many times its " +
                 "weight. It was driven 1.5 cm into the surface at ~0.75 m/s every step, which " +
                 "bounced it (impacts) instead of sliding.")]
        public float ballPressLoad = 1f;
        [Tooltip("While held, a ball does not bounce (its collider's bounciness is 0)")]
        public bool ballNoBounce = true;

        [Header("Orientation")]
        [Tooltip("A held object keeps the orientation it was picked up with: its rotation is frozen, " +
                 "so it only moves with the crosshair. Friction from a surface can no longer tip it " +
                 "while it slides (it wobbled and caught its edges), and turning the view does not " +
                 "turn it. Off: it turns with the view, held by a soft spring.")]
        public bool keepOrientation = true;

        public SoundBody Held => heldBody;
        public SoundBody Hover { get; private set; }

        Rigidbody held;
        SoundBody heldBody;
        Quaternion rotOffset;
        float savedDamping, savedAngularDamping;
        bool savedGravity;
        RigidbodyInterpolation savedInterp;
        RigidbodyConstraints savedConstraints;
        Quaternion holdRotation;
        Collider[] heldColliders;
        PhysicsMaterial[] savedMaterials;
        bool heldIsBall;
        Vector3 target;
        float jamFor;

        void Awake()
        {
            if (cam == null) cam = GetComponentInChildren<Camera>();
            if (cam == null) cam = Camera.main;
        }

        void Update()
        {
            var mouse = Mouse.current;
            Hover = null;
            if (held == null && cam != null &&
                Physics.Raycast(cam.transform.position, cam.transform.forward, out var hit, reach, mask, QueryTriggerInteraction.Ignore))
            {
                Hover = hit.rigidbody != null ? hit.rigidbody.GetComponent<SoundBody>() : null;
            }
            if (mouse == null || !FirstPersonController.LookEnabled) return;

            if (mouse.leftButton.wasPressedThisFrame)
            {
                if (held != null) Release(Vector3.zero);
                else TryGrab();
            }
            if (held != null && mouse.rightButton.wasPressedThisFrame)
            {
                float s = throwSpeed / Mathf.Max(1f, Mathf.Sqrt(held.mass));
                Release(cam.transform.forward * s);
            }
            float wheel = mouse.scroll.ReadValue().y;
            if (Mathf.Abs(wheel) > 0.01f)
                holdDistance = Mathf.Clamp(holdDistance + Mathf.Sign(wheel) * 0.15f, minHold, maxHold);
        }

        void TryGrab()
        {
            if (!Physics.Raycast(cam.transform.position, cam.transform.forward, out var hit, reach, mask, QueryTriggerInteraction.Ignore))
                return;
            var rb = hit.rigidbody;
            if (rb == null || rb.isKinematic || rb.mass > maxCarryMass) return;
            held = rb;
            heldBody = rb.GetComponent<SoundBody>();
            if (heldBody != null)
            {
                heldBody.held = true;
                heldBody.pressedOn = null;   // picked up: carried, not pressed
            }
            jamFor = 0f;
            holdDistance = Mathf.Clamp(hit.distance - pickUpLift, minHold, maxHold);
            savedGravity = rb.useGravity;
            savedDamping = rb.linearDamping;
            savedAngularDamping = rb.angularDamping;
            savedInterp = rb.interpolation;
            rb.useGravity = false;
            rb.linearDamping = 0f;
            rb.angularDamping = 0f;
            rb.interpolation = RigidbodyInterpolation.Interpolate;
            rb.angularVelocity = Vector3.zero;
            savedConstraints = rb.constraints;
            holdRotation = rb.rotation;
            if (keepOrientation) rb.constraints = savedConstraints | RigidbodyConstraints.FreezeRotation;
            // (keepOrientation off) keep its orientation relative to where the player faces
            rotOffset = Quaternion.Inverse(YawRotation()) * rb.rotation;
            SetIgnore(true);
            heldIsBall = heldBody != null && heldBody.description.shape == PaShape.Ball;
            heldColliders = rb.GetComponentsInChildren<Collider>();
            savedMaterials = new PhysicsMaterial[heldColliders.Length];
            for (int i = 0; i < heldColliders.Length; ++i)
            {
                savedMaterials[i] = heldColliders[i].sharedMaterial;
                if (heldIsBall && ballNoBounce) heldColliders[i].sharedMaterial = NoBounce(savedMaterials[i]);
            }
        }

        // a copy of the material with no bounce (friction kept), made once per material
        static readonly System.Collections.Generic.Dictionary<PhysicsMaterial, PhysicsMaterial> noBounce =
            new System.Collections.Generic.Dictionary<PhysicsMaterial, PhysicsMaterial>();
        static PhysicsMaterial noBounceDefault;
        static PhysicsMaterial NoBounce(PhysicsMaterial m)
        {
            if (m == null)
                return noBounceDefault != null ? noBounceDefault : noBounceDefault = new PhysicsMaterial("held (no bounce)")
                    { bounciness = 0f, bounceCombine = PhysicsMaterialCombine.Minimum };
            if (noBounce.TryGetValue(m, out var c) && c != null) return c;
            c = new PhysicsMaterial(m.name + " (held, no bounce)")
            {
                dynamicFriction = m.dynamicFriction, staticFriction = m.staticFriction,
                frictionCombine = m.frictionCombine,
                bounciness = 0f, bounceCombine = PhysicsMaterialCombine.Minimum,
            };
            noBounce[m] = c;
            return c;
        }

        public void Release(Vector3 throwVelocity)
        {
            if (held == null) return;
            SetIgnore(false);
            if (heldColliders != null)
                for (int i = 0; i < heldColliders.Length; ++i)
                    if (heldColliders[i] != null) heldColliders[i].sharedMaterial = savedMaterials[i];
            heldColliders = null;
            savedMaterials = null;
            held.useGravity = savedGravity;
            held.linearDamping = savedDamping;
            held.angularDamping = savedAngularDamping;
            held.interpolation = savedInterp;
            held.constraints = savedConstraints;
            if (throwVelocity != Vector3.zero) held.linearVelocity += throwVelocity;
            if (heldBody != null)
            {
                heldBody.held = false;
                heldBody.pressedOn = null;
            }
            held = null;
            heldBody = null;
        }

        void SetIgnore(bool ignore)
        {
            if (playerCollider == null || held == null) return;
            foreach (var c in held.GetComponentsInChildren<Collider>()) Physics.IgnoreCollision(c, playerCollider, ignore);
        }

        Quaternion YawRotation() => Quaternion.Euler(0f, cam.transform.eulerAngles.y, 0f);

        void FixedUpdate()
        {
            if (held == null) return;
            Vector3 origin = cam.transform.position, fwd = cam.transform.forward;
            target = origin + fwd * holdDistance;

            // Something under the crosshair closer than the hold point: press the
            // object onto it (so it slides there) instead of pushing through.
            var b = HalfExtentAlong(held, Vector3.up);
            var hits = Physics.RaycastAll(origin, fwd, holdDistance + b, mask, QueryTriggerInteraction.Ignore);
            float best = float.MaxValue;
            RaycastHit bestHit = default;
            foreach (var h in hits)
            {
                if (h.rigidbody == held) continue;
                if (playerCollider != null && h.collider == playerCollider) continue;
                if (h.distance < best) { best = h.distance; bestHit = h; }
            }
            SoundBody pressing = null;
            Vector3 pressNormal = Vector3.zero;
            float ballExt = 0f;
            if (best < float.MaxValue)
            {
                float ext = HalfExtentAlong(held, bestHit.normal);
                Vector3 onSurface = bestHit.point + bestHit.normal * (ext - pressDepth);
                if ((onSurface - origin).magnitude < holdDistance + 0.01f)
                {
                    target = onSurface;
                    pressing = bestHit.collider.GetComponentInParent<SoundBody>();
                    pressNormal = bestHit.normal;
                    ballExt = ext;
                }
            }
            if (heldBody != null) heldBody.pressedOn = pressing;

            Vector3 v = (target - held.position) * (follow / Time.fixedDeltaTime);
            if (heldIsBall && pressNormal != Vector3.zero)
            {
                // Along the surface normal a held ball closes half its gap to the surface
                // per step (fast from afar, no overshoot) and then pushes on with a speed
                // the contact stops every step: impulse m v per step = ballPressLoad x its
                // weight. Never faster into it than that, so it never bounces.
                Vector3 n = pressNormal;
                float gapToSurface = Vector3.Dot(held.position - bestHit.point, n) - ballExt;
                float press = ballPressLoad * Physics.gravity.magnitude * Time.fixedDeltaTime;
                float toward = Mathf.Max(0f, gapToSurface * (follow / Time.fixedDeltaTime) + press);
                v = (v - n * Vector3.Dot(v, n)) - n * toward;
            }
            held.linearVelocity = Vector3.ClampMagnitude(v, maxSpeed);

            if (keepOrientation)
            {
                // rotation frozen: no torque turns it; undo any drift of the solver
                held.angularVelocity = Vector3.zero;
                if (Quaternion.Angle(held.rotation, holdRotation) > 0.01f) held.MoveRotation(holdRotation);
            }
            else
            {
                Quaternion want = YawRotation() * rotOffset;
                Quaternion delta = want * Quaternion.Inverse(held.rotation);
                delta.ToAngleAxis(out float angle, out Vector3 axis);
                if (angle > 180f) angle -= 360f;
                held.angularVelocity = float.IsFinite(axis.x) && Mathf.Abs(angle) > 0.01f
                    ? axis * (angle * Mathf.Deg2Rad * 0.3f / Time.fixedDeltaTime)
                    : Vector3.zero;
            }

            // snagged far away, or wedged: the hold keeps forcing it into geometry
            float gap = (held.position - target).magnitude;
            jamFor = gap > jamDistance ? jamFor + Time.fixedDeltaTime : 0f;
            if (gap > 1.5f || jamFor > jamTime) Release(Vector3.zero);
        }

        static float HalfExtentAlong(Rigidbody rb, Vector3 dir)
        {
            float best = 0f;
            foreach (var c in rb.GetComponentsInChildren<Collider>())
            {
                if (c is SphereCollider s)
                {
                    best = Mathf.Max(best, s.radius * MaxAbs(s.transform.lossyScale));
                    continue;
                }
                var e = c.bounds.extents;   // world AABB: fine for a rough press point
                best = Mathf.Max(best, Mathf.Abs(dir.x) * e.x + Mathf.Abs(dir.y) * e.y + Mathf.Abs(dir.z) * e.z);
            }
            return best;
        }

        static float MaxAbs(Vector3 v) => Mathf.Max(Mathf.Abs(v.x), Mathf.Max(Mathf.Abs(v.y), Mathf.Abs(v.z)));
    }
}
