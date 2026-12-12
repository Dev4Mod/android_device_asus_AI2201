# Headers do kernel pré-compilado: o soong (build/soong/cc/cc.go) lê esta variável do ambiente
# para trocar qti_kernel_headers/generated_kernel_headers por prebuilt_kernel_headers.
export TARGET_PREBUILT_KERNEL_HEADERS=device/asus/AI2201-kernel/kernel-headers.tar.gz
