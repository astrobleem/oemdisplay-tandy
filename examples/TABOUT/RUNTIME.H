/* W16 places its exact identity in the first entry of GetDOSEnvironment.
 * This is an explicit cooperative marker, not a CPU/version heuristic.
 * Stop at the first mismatch: at most nine bytes, including the entry NUL.
 * No BIOS access, arbitrary memory search, or DLL discovery is involved. */
static int w16Runtime(const char ABOUT_FAR *env)
{
    static const char marker[] = "W16=ELKS";
    unsigned i;
    if (!env)
        return 0;
    for (i = 0; i < sizeof(marker); ++i)
        if (env[i] != marker[i])
            return 0;
    return 1;
}
