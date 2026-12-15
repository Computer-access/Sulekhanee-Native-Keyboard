// Default keyboard of a language in TSF (the one Alt+Shift switches to), and the
// keyboard layouts TSF has enabled for a language (D36).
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

    // TF_INPUTPROCESSORPROFILE (msctf.h)
    [StructLayout(LayoutKind.Sequential)]
    struct TfProfile {
        public uint dwProfileType;
        public ushort langid;
        public Guid clsid;
        public Guid guidProfile;
        public Guid catid;
        public IntPtr hklSubstitute;
        public uint dwCaps;
        public IntPtr hkl;
        public uint dwFlags;
    }

    [ComImport, Guid("71C6E74D-0F28-11D8-A82A-00065B84435C"), InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
    interface IEnumTfInputProcessorProfiles {
        void Clone();                    // not used (vtable slot)
        [PreserveSig] int Next(uint count, [Out, MarshalAs(UnmanagedType.LPArray, SizeParamIndex = 0)] TfProfile[] profiles, out uint fetched);
    }

    [ComImport, Guid("71C6E74C-0F28-11D8-A82A-00065B84435C"), InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
    interface ITfInputProcessorProfileMgr {
        void ActivateProfile();          // not used (vtable slots)
        void DeactivateProfile();
        void GetProfile();
        [PreserveSig] int EnumProfiles(ushort langid, out IEnumTfInputProcessorProfiles profiles);
    }

    [ComImport, Guid("33C53A50-F456-4884-B049-85FD643ECFED")]
    class TfInputProcessorProfiles { }

    public static class TsfDefault {
        const uint TF_PROFILETYPE_KEYBOARDLAYOUT = 2;
        const uint TF_IPP_FLAG_ENABLED = 2;
        const uint ILOT_UNINSTALL = 1;

        [DllImport("input.dll", CharSet = CharSet.Unicode, SetLastError = true)]
        static extern bool InstallLayoutOrTip(string layoutOrTip, uint flags);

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

        // HKLs (8 hex digits, "FA51044B") of the keyboard layouts that TSF has enabled for the
        // language: what the language offers besides text services, listed or not.
        public static string[] EnabledLayouts(ushort langid) {
            var list = new System.Collections.Generic.List<string>();
            var p = (ITfInputProcessorProfileMgr)new TfInputProcessorProfiles();
            IEnumTfInputProcessorProfiles e = null;
            try {
                if (p.EnumProfiles(langid, out e) != 0 || e == null) return list.ToArray();
                var one = new TfProfile[1];
                uint got;
                while (e.Next(1, one, out got) == 0 && got == 1) {
                    if (one[0].dwProfileType == TF_PROFILETYPE_KEYBOARDLAYOUT && (one[0].dwFlags & TF_IPP_FLAG_ENABLED) != 0)
                        list.Add(((uint)one[0].hkl.ToInt64()).ToString("X8"));
                }
            } finally {
                if (e != null) Marshal.ReleaseComObject(e);
                Marshal.ReleaseComObject(p);
            }
            return list.ToArray();
        }

        // Removes "044B:A501044B" (language:layout) from the user's keyboards.
        public static bool Uninstall(string layoutOrTip) {
            return InstallLayoutOrTip(layoutOrTip, ILOT_UNINSTALL);
        }

        // Makes the text service profile the language's default; returns the HRESULT.
        public static int Set(ushort langid, Guid clsid, Guid profile) {
            var p = (ITfInputProcessorProfiles)new TfInputProcessorProfiles();
            try { return p.SetDefaultLanguageProfile(langid, ref clsid, ref profile); }
            finally { Marshal.ReleaseComObject(p); }
        }
    }
}
