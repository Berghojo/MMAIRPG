# Source this (". tools/gpu-env.sh") to run the client on the best GPU.
# On WSL2, Mesa otherwise falls back to llvmpipe (software) or picks the first D3D12 adapter, which is
# often the integrated GPU. This selects Mesa's d3d12 driver and the discrete adapter by name.
#   MM_GPU=<name substring>   force an adapter (e.g. MM_GPU=AMD); MM_GPU=software forces llvmpipe.
# Variables you already exported are left alone.
if [ "${MM_GPU:-}" = software ]; then
  export LIBGL_ALWAYS_SOFTWARE=1
elif [ -e /dev/dxg ]; then
  export GALLIUM_DRIVER="${GALLIUM_DRIVER:-d3d12}"
  if [ -z "${MESA_D3D12_DEFAULT_ADAPTER_NAME:-}" ]; then
    if [ -n "${MM_GPU:-}" ]; then
      export MESA_D3D12_DEFAULT_ADAPTER_NAME="$MM_GPU"
    elif command -v nvidia-smi >/dev/null 2>&1 && nvidia-smi -L >/dev/null 2>&1; then
      export MESA_D3D12_DEFAULT_ADAPTER_NAME=NVIDIA
    fi
  fi
fi
