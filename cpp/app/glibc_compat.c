/* PortMaster: the cross libstdc++ (gcc 11) refers to __libc_single_threaded (glibc 2.32+).
   Device glibc 2.31 lacks it; 0 keeps every atomic reference count atomic. */
char __libc_single_threaded = 0;
