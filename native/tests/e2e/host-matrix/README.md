# Luban's host-matrix scenarios

The host matrix (the hosts users have: AppArmor's user-namespace restriction, distributions' kernels
and LSMs, no sudo) is xlings' harness (openxlings/xlings `tests/e2e/host-matrix/`); these are
Luban's scenarios for it. Run them with an xlings release archive and this repository's luban:

```bash
bash <xlings checkout>/tests/e2e/host-matrix/run.sh --tarball <xlings release .tar.gz> \
    --evidence target/host-matrix --suite tests/e2e/host-matrix/scenarios --luban <luban> \
    --scenarios "luban edition agent upgrade terminal inside oldhome"
```

Each scenario sources the harness's `lib.sh` and then `scenarios/luban-layout.sh`, which gives the
program the name a release gives it (`X` runs xlings, `L` runs luban-native).
