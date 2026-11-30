"""Validate graphics/diagnostics hook targets against an Il2CppDumper dump.

Usage: python tests/verify_graphics_hooks.py ../apk/6.1.1/dump.cs
This checks the target artifact, not runtime hooking success.
"""
from pathlib import Path
import re
import sys

required = {
    ("Solis.OutGame", "CostumeEnvironmentPresenter"): ["class CostumeEnvironmentPresenter : CostumeEnvironmentPresenterBase<CostumeEnvironmentModel>"],
    ("Solis.OutGame", "CostumeEnvironmentPresenterBase"): ["protected CharacterOrbitController _orbitController;", "public void SetActiveDof(bool isActive)"],
    ("Solis.OutGame", "CharacterOrbitController"): ["private CharacterOrbitCinemachine _orbitCinemachine;"],
    ("Solis.OutGame", "CharacterOrbitCinemachine"): ["private CharacterOrbitCinemachineModel _model;", "public void Rotation(Vector2 diffDelta)",
        "protected override void PostPipelineStageCallback(CinemachineVirtualCameraBase vcam, CinemachineCore.Stage stage, ref CameraState state, float deltaTime)"],
    ("Solis.OutGame", "CharacterOrbitCinemachineModel"): ["private readonly CharacterOrbitCinemachineModel.FloatRange <RotateXRange>k__BackingField;",
        "public CharacterOrbitCinemachineModel.FloatRange get_RotateXRange()", "public void AddRotate(Vector2 diffDelta)", "public Vector2 get_Rotate()",
        "private float _currentDistance;", "private readonly CharacterOrbitCinemachineModel.InterpolatedFloat <FocalLength>k__BackingField;",
        "public CharacterOrbitCinemachineModel.InterpolatedFloat get_FocalLength()"],
    ("", "CharacterOrbitCinemachineModel.InterpolatedFloat"): ["public float finalData;"],
    ("", "CinemachineCore.Stage"): ["public const CinemachineCore.Stage Aim = 1;"],
    ("", "CharacterOrbitCinemachineModel.FloatRange"): ["private float _minValue;", "private float _maxValue;"],
    ("Solis.Common.Live", "SolisLivePlayerBase"): ["protected SolisActorLayout _actorLayout;"],
    ("Solis.Photography", "PhotographyPreviewContentPresenter"): ["private void Bind()"],
    ("Solis.Photography", "PhotographyMainBase"): ["private void ResetCameraRender()", "protected IPhotographyContent _content;"],
    ("Solis.Photography", "Photography360LiveContentPresenter"): ["private void Bind()", "private void ResetCameraRender()", "private bool _isPreview;",
        "private Photography360LiveContentView _contentView;", "private Photography360LiveControlPresenter _livePresenter;"],
    ("Solis.Photography", "Photography360LiveContentView"): ["private SolisButton _endButton;"],
    ("Solis.Photography", "Photography360LivePresenter"): ["private PhotographyCommonUIPresenter _commonUi;", "private Photography360LiveContentPresenter _content;", "private GameObject _horizontalRenderTarget;"],
    ("Solis.Photography", "PhotographyPresenter"): ["private PhotographyCommonUIPresenter _commonUi;", "private PhotographyPreviewContentPresenter _previewContent;",
        "private GameObject _horizontalRenderTarget;"],
    ("Solis.Photography", "PhotographyLivePresenter"): ["private PhotographyLiveModePresenter _livePresenter;"],
    ("Solis.Photography", "PhotographyLiveModePresenter"): ["private bool get_IsMvMode()", "private PhotographyLive3DPresenter _3DPresenter;"],
    ("Solis.Photography", "Photography360LiveControlPresenter"): ["private Photography360Live3DPresenter _livePresenter;"],
    ("Solis.Photography", "PhotographyCommonUIPresenter"): ["public void SetActiveBlackScreen(bool isActive)"],
    ("UnityEngine.Rendering", "RenderPipelineManager"): ["internal static void EndCameraRendering(ScriptableRenderContext context, Camera camera)"],
    ("VL", "VLCameraController"): ["public static IVLCameraController get_Instance()"],
    ("VL.Rendering", "VLSRPCameraController"): ["public Vector2 aspectRatio;", "public void UpdateRenderTarget()"],
    ("UnityEngine", "Component"): ["public Component GetComponentInParent(Type t)", "public Transform get_transform()",
        "public GameObject get_gameObject()", "public Component[] GetComponentsInChildren(Type t, bool includeInactive)"],
    ("UnityEngine", "Transform"): ["public Transform get_parent()", "public Transform Find(string n)",
        "public void SetParent(Transform parent, bool worldPositionStays)", "public void set_localScale(Vector3 value)"],
    ("UnityEngine", "GameObject"): ["public Transform get_transform()", "public void .ctor(string name)"],
    ("UnityEngine", "Object"): ["public static void Destroy(Object obj)"],
    ("UnityEngine", "SkinnedMeshRenderer"): ["public Transform[] get_bones()", "public void set_bones(Transform[] value)"],
    ("VL.Core", "VLActorModelParts"): ["public List<SkinnedMeshRenderer> skinRenderers;",
        "private bool RegisterBone(Transform bone, int layer)", "protected bool UpdateSkinnedMeshRenderers(Transform rootTransform)"],
    ("UnityEngine", "RectTransform"): [sig for name in ("anchorMin", "anchorMax", "sizeDelta", "anchoredPosition")
        for sig in (f"public Vector2 get_{name}()", f"public void set_{name}(Vector2 value)")],
    ("UnityEngine", "Screen"): ["public static int get_width()", "public static int get_height()", "public static Rect get_safeArea()"],
    ("Solis.Common", "SolisQualityManager"): [
        "public void ApplySetting()", "private void Update()",
        "public void set_TargetFrameRate(float value)", "public int MaxBufferPixel;",
        "public int QualitySettingsLevel;", "public float MinBufferScale;"],
    ("Solis.Common", "ScreenOrientationControllerBase"): [
        "public void SetOrientation(OrientationType orientationType)",
        "private UniTask InternalSetOrientationAsync(OrientationType orientationType, CancellationToken ct)"],
    ("UnityEngine", "Application"): ["public static void set_targetFrameRate(int value)"],
    ("UnityEngine", "DebugLogHandler"): [
        "internal static void Internal_Log(LogType level, LogOption options, string msg, Object obj)",
        "internal static void Internal_LogException(Exception ex, Object obj)"],
    ("UnityEngine", "CanvasRenderer"): ["public void SetTexture(Texture texture)"],
    ("UnityEngine.Rendering.Universal", "UniversalRenderPipelineAsset"): [
        "public void set_renderScale(float value)"],
    ("UnityEngine.Rendering.Universal", "PlanarReflections"): ["private float GetScaleValue()"],
    ("VL.PostProcessing", "VLDOF"): ["public bool IsActive()"],
    ("ActorSwing", "ActorSwingBreastBone"): [
        "public float damping;", "public float stiffness;", "public float spring;",
        "public float average;", "public bool useArmCorrection;", "public LimitInfo limitInfo;",
        "public Transform leftBreast;", "public Transform rightBreast;", "public void SetDirty()"],
    ("ActorSwing", "LimitInfo"): ["public int useLimit;", "public Vector2Int axisX;",
        "public Vector2Int axisY;", "public Vector2Int axisZ;"],
    ("ActorSwing", "ActorSwingRig"): ["public void RegisterBones(ActorSwingInitializeData initialData)",
        "public bool Initialize(Animator animator)", "public void Destroy()", "public void Clear()",
        "private void OnEnable()", "private void OnDisable()", "public bool get_isInitialized()",
        "public IEnumerable<ActorSwingBreastBone> get_breastBones()"],
    ("ActorSwing", "ActorSwingRigData"): ["public List<ActorSwingBreastBone> get_breastBones()"],
    ("UnityEngine", "ImageConversion"): ["public static byte[] EncodeToPNG(Texture2D tex)"],
    ("UnityEngine", "Texture2D"): ["public void .ctor(int width, int height, TextureFormat textureFormat, bool mipChain)",
        "public void ReadPixels(Rect source, int destX, int destY, bool recalculateMipMaps)",
        "public void Apply(bool updateMipmaps, bool makeNoLongerReadable)"],
    ("UnityEngine", "RenderTexture"): ["public static RenderTexture GetTemporary(int width, int height)",
        "public static void ReleaseTemporary(RenderTexture temp)", "public static RenderTexture get_active()",
        "public static void set_active(RenderTexture value)"],
    ("UnityEngine", "Graphics"): ["public static void Blit(Texture source, RenderTexture dest)"],
}

def check(path):
    namespace = ""
    current = None
    found = {key: set() for key in required}
    with path.open(encoding="utf-8-sig") as source:
        for line in source:
            if line.startswith("// Namespace: "):
                namespace = line[len("// Namespace: "):].strip()
                current = None
            if "// TypeDefIndex:" in line:
                match = re.search(r"\b(?:class|struct|enum) ([\w.]+)(?=[ :<])", line)
                if match:
                    key = (namespace, match[1])
                    current = key if key in required else None
            if current:
                for signature in required[current]:
                    if signature in line:
                        found[current].add(signature)
    missing = [(key, signature) for key, signatures in required.items()
               for signature in signatures if signature not in found[key]]
    for key, signature in missing:
        print(f"MISSING {key}: {signature}")
    if missing:
        raise SystemExit(1)
    print(f"PASS: {sum(map(len, required.values()))} verified members in {len(required)} target classes")

if __name__ == "__main__":
    check(Path(sys.argv[1] if len(sys.argv) > 1 else "../apk/6.1.1/dump.cs"))
