using System;
using FMODUnity;
using UnityEngine;

namespace ProcAudio
{
    /// <summary>
    /// Anything that takes part in a contact sound.
    ///
    /// Dynamic objects (with a Rigidbody) have an FMOD event, event:/Objects/&lt;Name&gt;,
    /// with their own body baked into its ProcAudio Contact instrument. They forward
    /// their collisions to the ContactAudioManager, which decides who plays.
    ///
    /// Static surfaces (floor, rug, table, walls) have no event: they are only ever
    /// the target of a contact, described to the object's event through its
    /// Target parameters. Colliders on child objects count as this body.
    /// </summary>
    public class SoundBody : MonoBehaviour
    {
        public string displayName = "Object";
        [Tooltip("What the plug-in models when this body is the TARGET of a contact. For objects, " +
                 "keep it in step with the body baked into the FMOD event.")]
        public BodyDescription description =
            BodyDescription.Make(PaShape.Ground, PaMaterial.Concrete, 4f, PaMount.BuiltIn);
        [Tooltip("This object's FMOD event (objects only; surfaces leave it empty)")]
        public EventReference soundEvent;

        /// <summary>Set by the grabber while the player holds this object.</summary>
        [NonSerialized] public bool held;
        /// <summary>While held: the surface the grabber is pressing it onto (null = carried in
        /// the air). Only a slide on this surface sounds.</summary>
        [NonSerialized] public SoundBody pressedOn;

        public Rigidbody Body { get; private set; }
        public bool IsDynamic => Body != null && !Body.isKinematic;
        public bool HasEvent => !soundEvent.IsNull;

        /// <summary>What it is doing (written by the ContactAudioManager, shown by the HUD).</summary>
        [NonSerialized] public string status = "";
        [NonSerialized] public string lastImpact = "";
        [NonSerialized] public float lastTouchTime = -1f;

        Vector3 startPos;
        Quaternion startRot;

        [Tooltip("Balls only: the Rigidbody's spin limit (rad/s). Unity's default, 50 rad/s, held " +
                 "the 6 cm steel ball to 1.55 m/s on the ramp (it stopped speeding up halfway down); " +
                 "rolling at v needs v / r: a 5 cm ball at 10 m/s spins at 400 rad/s.")]
        public float maxBallSpin = 1000f;

        [Tooltip("A covering (a rug, a plate) lying on this surface: contacts with that surface inside " +
                 "this body's footprint count as contacts with this body. A rug's collider is thin, so " +
                 "an object landing on it also touched the floor below, and every drop on the rug " +
                 "played the floor's hard click as well.")]
        public SoundBody liesOn;

        /// <summary>Coverings in the scene (bodies with liesOn set).</summary>
        public static readonly System.Collections.Generic.List<SoundBody> Coverings =
            new System.Collections.Generic.List<SoundBody>();
        Collider[] colliders;

        /// <summary>True if a point lies over this body's footprint (its colliders' world bounds, in
        /// the horizontal plane), no higher than a little above its top.</summary>
        public bool Covers(Vector3 p)
        {
            if (colliders == null) return false;
            foreach (var c in colliders)
            {
                if (c == null || !c.enabled) continue;
                var b = c.bounds;
                if (p.x >= b.min.x && p.x <= b.max.x && p.z >= b.min.z && p.z <= b.max.z && p.y <= b.max.y + 0.05f)
                    return true;
            }
            return false;
        }

        void Awake()
        {
            Body = GetComponent<Rigidbody>();
            colliders = GetComponentsInChildren<Collider>();
            if (Body != null && description.shape == PaShape.Ball)
                Body.maxAngularVelocity = maxBallSpin;
            startPos = transform.position;
            startRot = transform.rotation;
        }

        void OnEnable()
        {
            ContactAudioManager.Bodies.Add(this);
            if (liesOn != null) Coverings.Add(this);
        }

        void OnDisable()
        {
            ContactAudioManager.Bodies.Remove(this);
            Coverings.Remove(this);
        }

        // Only bodies with a Rigidbody receive these; static surfaces are found
        // through the collider of the other side.
        void OnCollisionEnter(Collision c) => ContactAudioManager.Instance?.Report(this, c, true);
        void OnCollisionStay(Collision c) => ContactAudioManager.Instance?.Report(this, c, false);

        public string Describe() =>
            Body != null ? $"{description.Pretty()} · {Body.mass:0.###} kg" : description.Pretty();

        public string Status()
        {
            if (Body != null && Body.IsSleeping()) return "at rest";
            if (Time.time - lastTouchTime > 0.1f) return "in the air";
            return status.Length > 0 ? status : "touching";
        }

        public void ResetPose()
        {
            if (Body == null) return;
            Body.linearVelocity = Vector3.zero;
            Body.angularVelocity = Vector3.zero;
            Body.position = startPos;
            Body.rotation = startRot;
            transform.SetPositionAndRotation(startPos, startRot);
        }
    }
}
