# Getting the AAX plugins into regular Pro Tools

The build makes `MAGE.aaxplugin`, `MAGE Spell.aaxplugin`, `MAGE Attuner.aaxplugin`, `MAGE Orb.aaxplugin`, `MAGE Omen.aaxplugin`, `MAGE Familiar.aaxplugin` and `MAGE Hex.aaxplugin`.
Regular Pro Tools only loads AAX plugins that are signed with PACE's tools. Without that
signature they load only in the **Pro Tools Developer** build, which is fine for testing.

## One-time setup (free, but needs approval from Avid)

1. **Join Avid's developer program.** Sign up at developer.avid.com and accept the AAX
   agreement. That account also lets you download Pro Tools Developer.
2. **Create an iLok account** at ilok.com, if you don't have one already.
3. **Request PACE signing.** Through the Avid developer portal, ask for the PACE
   "Eden" signing tools for AAX. Avid passes the request to PACE, who send you:
   - the `wraptool` command-line tool, and
   - a **wrap configuration GUID** for your account.
   Approval usually takes a few days.
4. **Apple signing identity.** `wraptool` also signs with an Apple certificate. PACE's
   instructions say which kind they accept; a paid Apple Developer ID may be required
   for plugins you share with other Macs.

## Signing each build

Sign the AAX plugins after building and before packaging. `packaging/package.sh` keeps a
valid signature as it is, so it won't undo this step.

```bash
for p in build/*_artefacts/Release/AAX/*.aaxplugin; do
  wraptool sign --verbose \
    --account "<your iLok account>" \
    --wcguid "<your wrap configuration GUID>" \
    --signid "<your Apple signing identity>" \
    --in "$p" --out "$p"
done
packaging/package.sh build
```

Once you have the tools and the GUID, this can become a build step (locally and in CI),
with the account details kept out of the repository (for example in GitHub secrets).
