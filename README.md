# Night Shift

Work the midnight shift at Ronny's Mile 17 Food Mart. Learn the routines of three regulars, watch the cameras and decide whom to serve.

## Requirements
- Windows, Unreal Engine 5.8 (or adjust EngineAssociation for your installed compatible UE5 version)
- Visual Studio C++ game development workload and Windows SDK
- Git and Git LFS for future art assets

## Run
From a PowerShell terminal in this repository:

```powershell
powershell -ExecutionPolicy Bypass -File .\scripts\BuildAndRun.ps1
```

If autodetection fails:
```powershell
powershell -ExecutionPolicy Bypass -File .\scripts\BuildAndRun.ps1 -UE "C:\path\UE_5.8"
```

Use -BuildOnly to compile without starting the game, or -Editor to open the editor. The store is constructed at runtime; in the editor use Play. The default map is the built-in Entry map.

## Controls
Click a name to select the first customer or press 1, 2 or 3. Up and Down also cycle through the list. Click the version beside a name to cycle through the available visits. For the older woman, B cycles through Normal, Clock, Shelf hand and Random. Start BuildAndRun.ps1 with -ShelfHand to open the menu with her new visit selected. Space changes the selected customer's version. V, B and M change the versions of the businessman, older woman and frightened man respectively.

Use the left and right arrows to choose Italian, English, Spanish, French or subtitles off. Voices always play in English. Click Start shift or press Enter to read Ronny's instructions. Press N or Enter to put the note down. N opens it again near the till. Reading pauses the customers and the waiting clock.

Use WASD and the mouse to move and look. At the till, E scans one item, F takes payment after the last scan, and R refuses the sale. C opens or closes the four live camera feeds. T restarts with the same setup. Backspace resets the shift and returns to the selection screen with your choices intact.

## Status
Run the full setup script after updating so that Unreal refreshes the facial rig and hair materials. The English recordings ship as mono signed 16-bit little-endian PCM at 24 kHz. No speech engine or network call is needed for dialogue during play.

| Key | Customer | What stays the same |
|---|---|---|
| 1 | Businessman | Red tie, watch and phone. Checks his work schedule and buys one cold coffee. |
| 2 | Older woman | Silver hair, wire glasses, necklace, tilted head. Checks the clock and bends down to pick up a single carton of milk. |
| 3 | Frightened man | Hoodie, dark watch, energy drink and jerky. Checks behind him on entry and says someone followed him. He glances back at the door, taps one foot and speaks again after 6, 13 and 22 seconds at the till. |

The selected customer arrives at midnight. The other two follow in menu order at 02:00 and 04:00, wrapping from the bottom to the top. Each person's version follows them in the schedule. Random gives each customer a 50% chance of an anomaly. For the older woman, anomalous visits split evenly between the clock and the shelf hand. The default shift starts with the businessman. Only the frightened man defaults to Anomaly. Resolve all three visits to finish at 06:00.

The businessman sometimes looks straight at camera 02 as he turns into the aisle. Watch his eyes and mouth. The rest of his routine, including the phone and the coffee, stays the same. Accepting payment from the anomalous customer triggers an automatic turn toward the TV, a sudden loud scream and a jump scare at the counter.

If you refuse him, watch the front window under OPEN 24 HOURS. Press E by the till to pick up the phone. After ten seconds unanswered, the call goes to speaker. Once Ronny finishes, you have ten seconds to reach the inside of the front door and press E to turn the key. It is enough to start turning before the timer expires. The door returns to automatic operation once it is safe. Accepting his payment or missing the deadline returns you to midnight.

On the Shelf hand visit the older woman follows her usual route. Watch the top of the milk carton in the open dairy case. A second hand wearing her ring passes it to her. On refusal, listen at the dairy case as she exits. If served, she thanks you, picks up the milk and heads for the door. After three knocks and a plea from the fridge, walk over or let the game guide you after five seconds. The reveal stays in first person through the blackout. Backspace still returns to setup and T restarts the shift.

The older woman normally studies the clock for 4.5 seconds. On her Clock visit she stops for seven seconds and sheds black tears. The tears vanish before she shops. Both hands and the readout below the clock run backward from her arrival hour for the rest of the shift, even after she leaves. The HUD still shows the scheduled hour. Refuse her to see her stare, smile and walk away. Taking payment ends the shift and returns you to midnight.

The hurried customer speaks and looks over his shoulder as he enters. He scans the aisles and leans towards you as he pleads for service on every visit. After he sets down both items, compare his movements with camera 03 (C). The normal feeds show him as he is. In the anomaly, only the customer stands still on camera. You can close and reopen the monitor safely until you decide.

* Serve the ordinary customer and he grabs his groceries and runs. Refuse him and he runs off empty-handed. Ronny calls to demand an explanation. Answer with E at the till or wait ten seconds for speakerphone. The shift resets to midnight when he hangs up.
* Refuse the anomaly to continue the shift. Take his payment and he leaves both items on the counter and bolts. The store stays quiet indefinitely until you open CCTV. He is still there. After his first line, camera 03 takes over the screen. The attack ends at midnight.

The lines and translations live in `Source/NightShift/ShiftDialogue.h` and `NightShiftDialogue.cpp`. The timing rules live in `ShiftRules.h` and `NightEncounter.h`.

Each of the 14 dialogue cues has four English recordings. The game remembers the previous recording for each cue in `Saved/DialogueTakes.bin` so consecutive visits use different lines. Breathing follows each customer's chest motion and is audible only at close range.

The four cameras point toward the entrance, aisles, till and refrigerated cases. They capture only while the monitor is open. Turn around behind the register to see the VISTA television playing an original cartoon with a rabbit and a bee. The silent broadcast starts at a random point in its day and night cycle.

## Environment pass 0.2
New storefront with automatic sliding doors, roadside parking and trees, product packages and labels, refrigerated cases, wall clock and a synthesized entrance bell. Run with the same script. Primitive meshes remain placeholders for production assets.

## 0.3 — Product art and physical shopping
BuildAndRun generates original PNG wrap artwork on Windows and imports materials through the UE editor Python commandlet on first run. Use -RegenerateArt to rebuild. No external asset purchases or downloads. 28 food and drink SKUs, varied custom UV-mapped mesh profiles, refrigerated dairy, deli and beverages. The same shelf actor is taken, carried and deposited on the counter; interrupted turns restore stock. The first-person phone and key interactions use a skinned hand and sleeve from the existing Rocketbox rig, with separate grips for each prop.

## 0.4 — Checkout set dressing
Silent alarm recessed under the counter; register, monitor, drawer, receipt printer, card terminal, candy rack, bags and store notices. Physical double-sided window sign and mounted price boards. No floating ALARM label. R remains the reject action.

## 0.4 — Human character pipeline
The first run also tries to fetch six selected rigged Microsoft Rocketbox avatars (MIT) using sparse Git checkout and imports FBX skeletal meshes. Internet is required for the initial asset fetch; later runs use local assets. A poseable mesh with procedural two-bone IK follows the existing shopping and placement state machine. If import or skeleton validation fails, existing placeholder bodies remain available. Use -SkipCustomerAssets for offline troubleshooting. Imported assets are not committed; see THIRD_PARTY_NOTICES.md. This is a first skinned-character integration, not yet validated photorealism or finished mocap. Adult profiles are provisional; the child companion is not yet implemented.

## 0.5 — Normality baseline
Three fixed customers, all normal, at 00:00 / 02:00 / 04:00. Serve all to finish at 06:00. Paid items are collected and carried out; refused items stay until reset. Two-handed IK and torso movement, source-diffuse material repair, printed product-image ads, painted walls and back-counter shelving. Generated art is illustrative, not photographic scans. Local Unreal validation required.

## 0.6 — Recognizable customer routines
The businessman walks around the gondola, checks a handheld phone, then shops. The older woman surveys the shop and stares at the wall clock. The hurried regular takes items quickly and always waits for payment. All three are normal during the baseline.

## 0.7 — Character polish
One-handed phone, safer reach poses, three distinct gait profiles, checkout clearance and facial animation where compatible eyelid bones exist. See architecture notes. Anomalies remain off.

## 0.8 — Customer and audio polish
Obstacle-expanded visibility graph, relaxed arm lengths, physical palm frame, bilateral facial bone lookup and blink envelope. Original instrumental store-radio loop Last Light at Mile 17, synthesized locally with no third-party music.

## 0.9 — Native motion pipeline
Fetches native Rocketbox neutral walk and idle FBX clips and imports them onto the existing avatar skeletons. Exports sampled local bone rotations and blends them into the runtime pose; prop interactions keep IK. Missing or incompatible motion files retain the procedural fallback. Bilateral lid translation is calibrated from the imported face rig. Engine validation required.

The Same Minute replaces the previous music: an original 20.48-second pulse and dissonant motif, with no external recordings. Face visibility pass: highest available skeletal LOD, no motion blur, gentle fill lights, less glossy materials.

## 0.10 — Businessman focus
Dedicated hand articulation based on phalanx directions, reduced phone offset and revised viewing pose, continuous blink clock with per-eye travel calibration, composed head orientation and slower, gaze-led pickup/withdrawal. Other profiles retain their own routines. Native motion source discovery accepts the actual FBX basename throughout the upstream tree.

## Elegant V3 — mandatory asset validation
The build prepares an isolated mesh, exact source body/head/opacity atlases, and checks saved material bindings. Setup errors are printed with the JSON report and stop the normal launch rather than silently displaying the old avatar. The phone grip uses calibrated Biped phalanges and a lower palm mounting point. No claim of visual certification until the game runs locally.

## Elegant V4 — source geometry isolation
A Blender preprocessing step retains only one high-detail skinned mesh and the original facial rig if supplied, eliminating stacked source LOD geometry. The clean FBX is imported into an isolated path with explicit source alpha/materials. Existing installed Blender is reused; otherwise the official portable 4.5.3 archive is downloaded to Saved/Tools and checked against its official SHA256 listing. The older motion samples are intentionally disabled for this customer until re-exported on the new joint basis. No old businessman asset fallback. The [E4] HUD marker distinguishes this build. Geometry and import reports are in Saved. Actual visuals require in-engine validation.

Native walk and idle are subsequently reimported specifically against the cleaned V4 skeleton, using a distinct motion cache. Failure is explicit and does not apply the obsolete motion samples. The geometry report also records finger and facial joints.

## Elegant V5 — unified UV atlas
The source TGA files are decoded and packed into a padded RGBA atlas before FBX export. Polygon UVs are remapped by original material and only one UV layer/material is exported. Alpha remains opaque for body/face, and retains the original hair/lash opacity; opacity RGB is neutral dark brown. A matching normal atlas is generated. This removes dependency on imported section-to-texture order. New isolated mesh and motion paths; head rotation limits reduced. [E5] identifies the build. No visual verification in Unreal yet.

E5 phone pose: estimate palm center from all four finger bases, then solve individual constrained finger angles once against the physical dimensions of the phone. Cache the resulting local rotations; log the average fingertip target error in centimeters. This geometric contact approximation does not validate the rendered skin surface.

## Mile 17 store and Cedar Hollow
Run `scripts/BuildAndRun.ps1` after updating to regenerate the printed shelf tags, weekly circular, package materials, glass and park surfaces. A build-only run skips this step. Both sides of the two shelving units are accessible. The rear passage runs along the weekly specials board. Cross the road opposite the automatic doors to reach the playground.

The original 84-second radio loop **After the Last Bus** starts with a quiet keyboard tune before the harmony slips and the pulse becomes uneven. The track keeps time outdoors. Through the open entrance it is muffled and quieter, and the closed doors cut it off. The player's position controls the mix even when using CCTV.

## E6 — verified original mesh renderer
The pinned Business_Male_01 facial FBX contains 3925 vertices, 7435 triangles, 80 skin clusters and material face counts 4122/2928/385. E6 validates the source hashes, topology and bind alignment. The hidden skeletal mesh provides the pose; the procedural mesh draws the original body and textured scalp (7050 triangles) with Unreal-facing winding. The remaining 385 masked hair-card triangles are validated but not drawn. Blinks and smiles use the original morph deltas. Source asset credit: Microsoft Rocketbox, MIT (see THIRD_PARTY_NOTICES.md).

The right-hand grip uses a fixed fit to this specific mesh and the 6.1 × 0.7 × 12.3 cm phone. `PhoneOffset` is in centimeters along the finger, knuckle and palm-normal axes; `PhoneMount` and the joint angles in `CalibratePhoneContact` are in radians. Refit them together if the model or phone dimensions change. The little finger supports the base while the thumb moves over the screen.

Run `scripts/BuildAndRun.ps1` without `-BuildOnly` once after updating. It refreshes the rig cache, saves the skeleton and imports native motion from `.max.fbx` or `.fbx` files. Check the log for both `native walk motion ready for customer 2` and `native idle motion ready for customer 2`. The walk follows distance traveled; the lowest skinned sole point supplies the vertical correction missing from rotation-only clips. To inspect the result, follow the first customer to the end of his loop, check the phone from both sides, then watch him resume shopping.
