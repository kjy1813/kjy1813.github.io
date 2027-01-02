# SDV process-inspection environment diagnosis

Status: `BLOCKED`, read-only diagnosis; no study workload was launched.

The study's previous host-wide executable-identity preflight stopped because
one process's `/proc/<pid>/exe` could not be inspected. A separately scoped
same-user preflight was also blocked by an inaccessible user-service process.
The stopped study and its original evidence remain preserved; neither was
resumed or reinterpreted as a successful comparison.

## Observed access boundary

The reader and target had the same UID, but the reader's effective capability
set was empty while the target's permitted set included `CAP_WAKE_ALARM`.
Reading `/proc/<pid>/exe` uses a `PTRACE_MODE_READ_FSCREDS` check. The Linux
common capability check requires the reader's effective capabilities to cover
the target's permitted capabilities, unless the reader has the applicable
`CAP_SYS_PTRACE`. The observed mismatch is therefore sufficient to explain a
denial if that check is reached. Target dumpability and user-namespace identity
were not independently verified, so the first or only denying check is unknown.

The observed `kernel.yama.ptrace_scope=1` must not be presented as the proven
direct cause: the documented Yama restriction concerns attach-mode checks,
whereas this procfs read uses a read-mode check. See the Linux manual pages
[`proc_pid_exe(5)`](https://man7.org/linux/man-pages/man5/proc_pid_exe.5.html)
and [`ptrace(2)`](https://man7.org/linux/man-pages/man2/ptrace.2.html).

## Options and approval boundaries

| Option | Current evidence and limitation | Approval |
|---|---|---|
| Existing user and full same-user scan | Blocked by an inaccessible same-user executable; no duplicate-workload absence can be asserted for it. | None to preserve the current no-go. |
| Experiment-dedicated OS user | May separate study processes from the existing user service; must still verify all processes in the declared scope and environmental interference. | Creating or configuring a user is an administrative change and needs prior user and administrator approval. |
| Unprivileged user/PID namespace | A nonprivileged user-namespace mapping probe returned `Operation not permitted`; the exact enforcing component was not established. A namespace-only PID view cannot establish host-wide process absence. | No policy change or privilege escalation was attempted. Any host-policy change needs prior approval. |
| Docker daemon | The existing daemon is reachable, but the socket is owned by root and Docker-group access is root-equivalent. A container-only process view is not host-wide proof. | Administrator-equivalent operations or container creation need prior user approval; none were performed. |
| Separately administered environment | Could provide independently verified process and CPU-isolation conditions, subject to that environment's actual configuration. | Prior user and environment-owner approval where required. |

No service was stopped and no kernel, security, power, clock, CUDA or global
setting was changed. The current SDV policy comparison remains blocked until
the chosen process-inspection condition is met. Any later replication needs a
new preregistration and fresh holdout; old stopped runs must not be resumed.
