# Borrowed body shapes

| File | Original | Author | Licence | Source |
|---|---|---|---|---|
| `female.npz` | "Body Female - Realistic" | Dan Ulrich | CC0 | Human Base Meshes bundle v1.4.1, https://download.blender.org/demo/asset-bundles/human-base-meshes/ |
| `male.npz` | "Body Male - Realistic" | Dan Ulrich | CC0 | the same bundle |

Only points and faces of the two bodies are kept. `borrowed_form.py` poses them like our own body, matches the girths and
draws our skin onto their surface; head, hands and feet stay ours. `human.py` then makes them stronger and curvier.

The bosses use the same two files: `titans/sculpted_hand.py` cuts out the hand and poses it at its joints, `titans/sculpted_face.py` measures the
head for masks, `titans/sculpted_saint.py` takes the busts for the stone saints of Sanctum-09.
