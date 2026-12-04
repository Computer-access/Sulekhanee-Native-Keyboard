// Default keyboard of a language in TSF (the one Alt+Shift switches to).
// Used by langlist.ps1 (Add-Type). ITfInputProcessorProfiles, msctf.h; only the
// vtable order matters for the methods that are not called.
using System;
using System.Runtime.InteropServices;

namespace Sulekhanee {
    [ComImport, Guid("1F02B6C5-7842-4EE6-8A0B-9A24183A95CA"), InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
    interface ITfInputProcessorProfiles {
        void Register();                 // not used (vtable slots)
        void Unregister();
        void AddLanguageProfile();
        void RemoveLanguageProfile();
        void EnumInputProcessorInfo();
        [PreserveSig] int GetDefaultLanguageProfile(ushort langid, ref Guid catid, out Guid clsid, out Guid profile);
        [PreserveSig] int SetDefaultLanguageProfile(ushort langid, ref Guid clsid, ref Guid profile);
    }

    [ComImport, Guid("33C53A50-F456-4884-B049-85FD643ECFED")]
    class TfInputProcessorProfiles { }

    public static class TsfDefault {
        static readonly Guid Keyboard = new Guid("34745C63-B2F0-4784-8B67-5E12C8701A31");  // GUID_TFCAT_TIP_KEYBOARD

        // "{clsid} {profile}" of the language's default keyboard text service, or "" (a layout / none).
        public static string Get(ushort langid) {
            var p = (ITfInputProcessorProfiles)new TfInputProcessorProfiles();
            try {
                Guid cat = Keyboard, clsid, profile;
                int hr = p.GetDefaultLanguageProfile(langid, ref cat, out clsid, out profile);
                if (hr != 0 || clsid == Guid.Empty) return "";
                return clsid.ToString("B").ToUpper() + " " + profile.ToString("B").ToUpper();
            } finally { Marshal.ReleaseComObject(p); }
        }

        // Makes the text service profile the language's default; returns the HRESULT.
        public static int Set(ushort langid, Guid clsid, Guid profile) {
            var p = (ITfInputProcessorProfiles)new TfInputProcessorProfiles();
            try { return p.SetDefaultLanguageProfile(langid, ref clsid, ref profile); }
            finally { Marshal.ReleaseComObject(p); }
        }
    }
}
