# entity.cpp / object.cpp audit

our side: sa-mp's CEntity/CObject wrappers do not exist, the engine's CEntity/CPhysical/CObject are used directly. Net object state lives in source/Network/objectpool.cpp (NetObject) and objectmaterial.cpp.

| sa-mp function | our function | status | note |
|---|---|---|---|
| CEntity::GetMatrix/SetMatrix/GetSpeed/SetSpeed/GetTurnSpeed/SetTurnSpeed | engine GetMatrix, m_vecMoveSpeed, m_vecTurnSpeed | match | direct engine members |
| CEntity::Teleport | CObject::Teleport(vec,false) objectpool.cpp:151 | match | |
| CEntity::Add / Remove | CWorld::Add / Remove | match | |
| CEntity::GetBoundCentre, GetModelIndex, DoesExist, IsIgnored, IsStationary, DeleteRwObject, GetRwObject | engine members | match | not wrapped |
| CEntity::EnforceWorldBoundries / HasExceededWorldBoundries | none | missing | only used for vehicles/peds by other sa-mp files, see their audits |
| CEntity::GetCollisionFlag / SetCollisionFlag | m_nFlags.bUsesCollision | match | |
| CEntity::SetCollisionProcessed | engine SetCollisionProcessed (Entity.h:141) | mismatch-left | sa-mp also toggles flag bit 31; only engine code uses it |
| CEntity::GetEulerInverted | none | missing | only used by sa-mp turn speed code (todo in MoveObject) |
| CEntity::UpdateRwFrame | pObject->UpdateRwFrame() | match | |
| CEntity::ApplyMatrix | static ApplyMatrix objectpool.cpp:16 | match | Remove, SetMatrix, UpdateRwMatrix+Frame, Add |
| CEntity::GetDistanceToPoint | (v - pos).Magnitude() | match | |
| CEntity::ClearBackendFlag8 | MoveObject objectpool.cpp | fixed | physical flags bit 3 now cleared at end of MoveObject |
| CEntity::SetModelIndex | none | match | engine creates the object with its model, NetLoadModel loads it |
| CEntity::GetDistanceToLocalPlayer / GetDistanceToCamera | none | missing | only used by sa-mp ProcessStreaming, engine streaming used |
| CEntity::SetBackendHighFlag | CNetObjectPool::New | fixed | flags bit 31 (bTunnelTransition) now set on created objects |
| CEntity::RenderForModelPreview | none | missing | no model preview |
| CEntity::ApplyLinearSpeed | ProcessMovement objectpool.cpp:388 | match | pos + speed * timestep |
| CEntity::TestCollisionShapes and collision/LOS thunks | engine CWorld/CColModel | match | engine natives |
| CObject::SetRotation | PlaceObject objectpool.cpp:25 | match | opcode 0x453 equivalent |
| CObject::Stop | StopMotion objectpool.cpp:164 | match | |
| CObject::GetAngleDifference | none | missing | only needed by turn speed (todo) |
| CObject::Rotate | CMatrix::SetRotate in MoveObject | match | same euler formula |
| CObject::GetDistanceToTarget | ProcessMovement fRemaining | match | |
| CObject::AttachToVehicle / AttachToObject | ProcessAttachment objectpool.cpp:305 | match | opcodes 0x681/0x69a map to AttachEntityToEntity |
| CObject::Move | MoveObject objectpool.cpp:175 | fixed | added local player ProcessSurfing and ClearBackendFlag8; target euler/angleDelta skipped (todo) |
| CObject::GetMaterialSize | GetMaterialSize objectmaterial.cpp:60 | fixed | unknown size now rejected instead of defaulting to 256x128 |
| CObject::ConstructMaterialText / ShutdownMaterialText | CreateTextTexture / RenderText / Release | match | cfont into raster instead of d3dx font, same trigger on valid size |
| CObject::IsTimeVisible, ProcessStreaming, ClearModelFlag0, UpdateCachedCentre, Draw, Render | none | missing | sa-mp own object streaming/time visibility, engine streams real objects |
| CObject::Process | Process / ProcessMovement | mismatch-left | existing todo: z turn speed while rotating |
| CObject::Add / Remove | CWorld::Add / Remove | match | |
| CObject::~CObject | Delete objectpool.cpp:108 | match | COMMAND_DELETE_OBJECT equivalent, materials released |
| CObject::CObject | New objectpool.cpp:63 | fixed | 18631 fallback, draw distance, rotation match; high flag added |
| CObject::IsAdded, SetupLighting, RemoveLighting, BeforeMaterialRender, AfterMaterialRender | NetHook_ObjectRenderBegin/End | mismatch-left | no extra lighting pass |
| CObject::SetAttachedVehicle / SetAttachedObject | AttachToVehicle / AttachToObject objectpool.cpp:222 | match | sa-mp zeroes offsets on id 0xffff, ours leaves them |
| CObject::IsMoving | none | missing | bIsMoving checked directly |
| ObjectApplyMaterials / Save / Restore, ProcessMaterials | SwapAtomicMaterials / RenderEnd objectmaterial.cpp:338 | fixed | geometry prelit flag cleared with modulate and restored; surface properties not forced |
| CObject::SetMaterialText | SetMaterialText objectpool.cpp:271 | mismatch-left | ours forces white colour on text materials, sa-mp leaves it |
| CObject::SetMaterial | SetMaterial objectpool.cpp:247 | mismatch-left | model 0 blanktex missing (existing todo) |
| CObject::UpdateAttachedObjectRotation | ProcessAttachment (attach quat) | mismatch-left | different mechanism for non-synced rotation |

Counts (rows): match 18, fixed 6, mismatch-left 5, missing 7.
