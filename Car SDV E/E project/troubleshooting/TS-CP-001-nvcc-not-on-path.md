# TS-CP-001 — NVCC installed but missing from the default PATH

- Status: OPEN (cause confirmed; command-scoped workaround verified; no persistent environment change approved)
- First observed (YYYY-MM-DD HH:mm KST): 2026-12-11 22:48 KST
- Author / task / track: Hephaestus (OpenCode) / AGX-01, CP-01 / COMMON
- Baseline commit / branch: `cde6582` / `sdv/AGX-01-inventory`
- Environment and configuration: NVIDIA Jetson AGX Orin Developer Kit, Ubuntu 24.04.4 LTS, L4T R39.2.1; CUDA toolkit package 13.2.2-1, NVCC package 13.2.86-1. `/usr/local/cuda-13.2/bin` is not in the process PATH.
- Related requirement / test / run ID: AGX-01 / CP-01 environment inventory; no benchmark/run ID.

## 1. Symptom and impact
Expected: `nvcc --version` resolves the compiler for toolchain inventory or a later build. Observed: the shell reports `nvcc: command not found` and exits 127, although the CUDA compiler package and executable are installed. This can falsely suggest that CUDA/NVCC is absent and prevents invoking `nvcc` by its short command name in this shell. No project compilation was attempted; CMake is separately not installed.

## 2. Reproduction
On the recorded AGX environment:
```sh
nvcc --version
```
Observed output: `/bin/bash: line 1: nvcc: command not found`; exit 127.

Package/path checks:
```sh
dpkg-query -W -f='${Package} ${Version}\n' cuda-nvcc-13-2 cuda-toolkit-13-2
test -x /usr/local/cuda-13.2/bin/nvcc
```
Observed packages: `cuda-nvcc-13-2 13.2.86-1`, `cuda-toolkit-13-2 13.2.2-1`; executable exists.

## 3. Diagnosis
| Attempt | Hypothesis | Change / diagnostic | Observed result | Conclusion |
|---|---|---|---|---|
| 1 | CUDA/NVCC package is absent | Query installed CUDA toolkit/NVCC packages and package file list | Both packages are installed; package lists `/usr/local/cuda-13.2/bin/nvcc` | Package absence is disproven |
| 2 | The NVCC binary is broken or incompatible | Run the installed compiler by its full path | Reports CUDA compilation tools release 13.2, V13.2.86; exit 0 | Compiler executable runs |
| 3 | The compiler's directory is missing from PATH | Check PATH membership, reproduce bare command, then use a process-local PATH prefix | Directory not in PATH; bare command exits 127; scoped PATH invocation exits 0 | PATH omission explains the shell lookup failure |

## 4. Root cause
The compiler was installed under `/usr/local/cuda-13.2/bin`, but that directory was not present in the active process PATH. Package metadata and successful execution of that exact binary rule out a missing package or broken executable as the cause. Exact JetPack release and CUDA driver version remain unknown and are not needed to establish this shell command-resolution cause.

## 5. Resolution
Verified non-persistent workaround:
```sh
PATH=/usr/local/cuda-13.2/bin:$PATH nvcc --version
```
This invocation succeeded and reported release 13.2, V13.2.86. Also, invoking `/usr/local/cuda-13.2/bin/nvcc` directly works. No shell profile, system PATH, package, or device configuration was changed. A persistent PATH change was not made because it is outside this read-only inventory and requires owner direction.

## 6. Verification
- Same shell command without the PATH prefix: exit 127 (`command not found`).
- Same version check with the process-local PATH prefix: exit 0; reports CUDA compilation tools release 13.2, V13.2.86.
- No build, project test, or CUDA kernel was compiled. CMake is absent, so end-to-end project toolchain validation is NOT_RUN.
- No performance measurement or hardware stress test was performed.

## 7. Prevention / follow-up
Keep package installation and executable discovery distinct in future inventory: record both package version and command resolution. Before a project build, either use the explicit compiler path or obtain owner approval to add the CUDA bin directory to the intended session/build environment. Recheck a real CMake build when CMake becomes available. Incident remains OPEN until the intended build environment is established and validated; no installation is implied by this workaround.
