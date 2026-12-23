# --- libtpm rpm-spec ---

%define name      libtpms
%define version   0.10.3
%define release   0~dev1

# Valid crypto subsystems are 'freebl' and 'openssl'
%if "%{?crypto_subsystem}" == ""
%define crypto_subsystem openssl
%endif

# Valid build types are 'production' or 'debug'
%define build_type  production

Summary: Library providing Trusted Platform Module (TPM) functionality
Name:           %{name}
Version:        %{version}
Release:        %{release}%{?dist}
License:        BSD
Group:          Development/Libraries
Url:            http://github.com/stefanberger/libtpms
Source:         libtpms-%{version}.tar.gz
Provides:       libtpms-%{crypto_subsystem} = %{version}-%{release}

%if "%{crypto_subsystem}" == "openssl"
BuildRequires:  openssl-devel
%else
BuildRequires:  nss-devel >= 3.12.9-2
BuildRequires:  nss-softokn-freebl-devel >= 3.12.9-2
%if 0%{?rhel} > 6 || 0%{?fedora} >= 13
BuildRequires:  nss-softokn-freebl-static >= 3.12.9-2
%endif
BuildRequires:  nss-softokn-devel >= 3.12.9-2, gmp-devel
%endif
BuildRequires:  pkgconfig gawk sed
BuildRequires:  automake autoconf libtool bash coreutils gcc-c++

%if "%{crypto_subsystem}" == "openssl"
Requires:       openssl
%else
Requires:       nss-softokn-freebl >= 3.12.9-2, nss-softokn >= 3.12.9-2
%endif
Requires:       gmp

%description
A library providing TPM functionality for VMs. Targeted for integration
into Qemu.

%package        devel
Summary:        Include files for libtpms
Group:          Development/Libraries
Requires:       %{name}%{?_isa} = %{version}-%{release}

%description   devel
Libtpms header files and documentation.

%files
%defattr(-, root, root, -)
%{_libdir}/%{name}.so.%{version}
%{_libdir}/%{name}.so.0
%doc LICENSE README CHANGES

%files devel
%defattr(-, root, root, -)

%{_libdir}/%{name}.so
%dir %{_includedir}/%{name}
%attr(644, root, root) %{_libdir}/pkgconfig/*.pc
%attr(644, root, root) %{_includedir}/%{name}/*.h
%attr(644, root, root) %{_mandir}/man3/*

%prep
%setup -q

%build

%if "%{crypto_subsystem}" == "openssl"
%define _with_openssl --with-openssl
%endif

%if "%{build_type}" == "debug"
%define _enable_debug --enable-debug
%endif

%if "%{build_type}" == "debug"
CFLAGS=-O0
%endif
./autogen.sh \
        --with-tpm2 \
        --disable-static \
        --prefix=/usr \
        --libdir=%{_libdir} \
        %{?_with_openssl} \
        %{?_enable_debug}

make %{?_smp_mflags}

%check
make check

%install
install -d -m 0755 $RPM_BUILD_ROOT%{_libdir}
install -d -m 0755 $RPM_BUILD_ROOT%{_includedir}/libtpms
install -d -m 0755 $RPM_BUILD_ROOT%{_mandir}/man3

make %{?_smp_mflags} install DESTDIR=${RPM_BUILD_ROOT}

rm -f $RPM_BUILD_ROOT%{_libdir}/libtpms.la

%post -p /sbin/ldconfig

%postun -p /sbin/ldconfig

%changelog
* Mon Nov 30 2026 Stefan Berger - 0.10.3-1
- tpm2: Validate hierarchy policy hash algorithms when loading state
- tpm2: Validate authHashAlg when unmarshalling a SESSION
- tpm2: Validate auditHashAlg when unmarshalling PERSISTENT_DATA
- tpm2: Validate s_evictNvEnd when unmarshalling the volatile state
- tpm2: Fix integer encoding and input validation in TpmASN1
- tpm2: Fix bit shift and length checks in ASN1GetBitStringValue
- tpm2: Treat HASH_STATE of type HASH/HMAC with invalid hashAlg as empty
- tpm2: Normalize unsupported hashAlg in HASH_STATE_Unmarshal
- tpm2: Validate s_freeSessionSlots when unmarshalling the volatile state
- tpm2: Support marshalling and unmarshalling of SMAC state (GHSA-m5jc-r52r-v223)
- tpm2: Clear partially restored objects on unmarshalling failure
- tpm2: Unmarshal nullSeedCompatLevel into the given state (BUGFIX)
- tpm2: Check for NULL pointer of *value due to out-of-memory before using it
- tpm2: Fix false deduplication in RuntimeProfileDedupStrItems
- tpm2: Add an assert to detect integer underruns
- tpm2: Reject sequence objects when referenced in certain operations
- GHSA-3j28-cv9j-8gmr:
  - tpm2: validate hash context num and md_len on unmarshal
  - tpm2: Check for *size >= 0 before casting it to UINT32
  - tpm2: Enforce that no un/marshalled string is larger than MAX_PROFILE_SIZE
  - tpm2: Guard unmarshalling of hash state by rc == TPM_SUCCESS check
  - tpm2: Change offset from UINT16 to size_t to avoid integer overflow
  - tpm2: Set rc value in case of unexpected value of elements
  - tpm2: Add checks for *size < 0 before casting it to UINT32
  - tpm2: Enforce NUL-terminated string to have been read from stream
- tpm2: Check size of remaining buffer to avoid out-of-bounds access (CVE-2026-85769)
- tpm12: Avoid NULL pointer dereference in TPM_DelegateUpdateVerification
- tpm12: Check key != NULL instead of handle != 0 in TPM_KeyHandleEntry_Delete
- tpm12: Clean up allocated structure on error in TPM_PCRInfo*_CreateFromBuffer
- tpm12: only roll back entries LoadContext actually added
- tpm12: reject empty decrypted data
- tpm12: Reject zero-length input in AES TPM_SymmetricKeyData_Decrypt
- tpm12: Use uint32_t for outParamStart/End in TPM_Process_PcrReset
- tpm12: Limit the lockout wait time shift in TPM_Authdata_GetState
- tpm12: Check for end of input in TPM_PKCS1_PaddingType1Check (FreeBL)
- tpm12: Reset nvIndexCount if loading of TPM_NV_INDEX_ENTRIES fails to allocate
- tpm12: mask ADIP scheme byte of entityType in TPM_Process_DSAP
- tpm12: check buffer size before tag read in Seal and ActivateIdentity
- tpm12: Cast uint32_t to uint64_t to avoid integer overflow through addition (GHSA-mj5h-vxqm-vjf9)
- tpm12: Check stream_size first before accessing element of stream
- tpm12: Mark '1' as unsigned to allow for 31 bit shift
- tpm12: Address a FIXME to limit MSAlist number and wrong memory allocation (GHSA-q844-94j6-gj2p)
- tpm12: reject non-block-aligned CBC input in TPM_SymmetricKeyData_Decrypt (GHSA-627q-vjcr-3fjj)

- tpm2: Read attributes from proper NVRAM offset in NvFlushHierarchy
- tpm2: Add check rc == TPM_RC_SUCCESS before calling function
- tpm2: Limit the size of the profile to MAX_PROFILE_SIZE (32kb)
- tpm2: Check unmarshalled array_size against a reasonable maximum (1024b)
- tpm2: Replace a pAssert with an error log message and return error code
- tpm2: Use ~0 for max. StateFormatLevel when rolling back failure
- tpm2: Cast size_t variable to ssize_t to check for negative values
- tpm2: Improve OaepDecode constant-timeness (CVE-2026-6727)
- Sync: Clear OBJECT on ObjectFlush (CVE-2026-6726)
- tpm2: Adjust min. buffer size and add comment about min and max sizes
- tpm2: Limit the response buffer size indicator to the negotiated size
- tpm2: Add missing check for disallowed SHA1 HMAC creation
- tpm2: Only write the necessary number of bytes of command bitmaps
- tpm2: Base enabledCommands on command index rather than command code
- tpm2: Use marshalled size of OBJECT to see whether it fits into NVRAM
- tpm2: Limit array_size to current size of array (ppList/auditCommands) (BUGFIX)

* Fri Jan 02 2026 Stefan Berger - 0.10.2-1
- tpm2: Fix memory leak by freeing KDF context
- tpm2: Fix retrieval of updated IV when using OpenSSL >= 3.0 (CVE-2026-21444)

* Tue Jun 10 2025 Stefan Berger - 0.10.1-1
- tpm2: Fix potential out-of-bound access & abort due to HMAC signing issue (CVE-2025-49133)
- tpm2: fix build for LibreSSL 4.1.0
- tpm2: In CheckLockedOut replace TPM_RC_RETRY with TPM_RC_SUCCESS
- tpm2: Fix bugs in RuntimeProfileDedupStrItems
- tpm2 + test: Make it compilable on Debian GNU Hurd
- tpm2: Add asserts to silence compiler warning due to -Wstringop-overflow=
- tpm2: Add padding to OBJECT for 32bit targets

* Thu Nov 14 2024 Stefan Berger - 0.10.0-1
- Release of version 0.10.0 (rev. 183)

* Wed Sep 29 2021 Stefan Berger - 0.9.0-1
- Release of version 0.9.0 (rev. 164)

* Wed Feb 24 2021 Stefan Berger - 0.8.0-1
- Release of version 0.8.0 (rev. 162)

* Fri Jul 19 2019 Stefan Berger - 0.7.0-1
- Release of version 0.7.0 (rev. 150)

* Mon Jan 14 2018 Stefan Berger - 0.6.0-1
- Release of version 0.6.0 with TPM 2.0 support

* Mon Jun 30 2014 Stefan Berger - 0.5.2-1
- Updated to version 0.5.2
- coverity fixes
- fixes for ARM64 using __aarch64__

* Sat Jun 07 2014 Fedora Release Engineering <rel-eng@lists.fedoraproject.org> - 0.5.1-20.1
- Rebuilt for https://fedoraproject.org/wiki/Fedora_21_Mass_Rebuild

* Sat Aug 03 2013 Fedora Release Engineering <rel-eng@lists.fedoraproject.org> - 0.5.1-19
- Rebuilt for https://fedoraproject.org/wiki/Fedora_20_Mass_Rebuild

* Mon Mar 25 2013 Stefan Berger - 0.5.1-18
- Ran autoreconf for support of aarch64
- Checking for __arm64__ in code

* Thu Feb 14 2013 Fedora Release Engineering <rel-eng@lists.fedoraproject.org> - 0.5.1-17
- Rebuilt for https://fedoraproject.org/wiki/Fedora_19_Mass_Rebuild

* Thu Jul 19 2012 Fedora Release Engineering <rel-eng@lists.fedoraproject.org> - 0.5.1-16
- Rebuilt for https://fedoraproject.org/wiki/Fedora_18_Mass_Rebuild

* Fri Feb 17 2012 Peter Robinson <pbrobinson@fedoraproject.org> - 0.5.1-15
- Add dist tag as required by package guidelines

* Fri Jan 27 2012 Stefan Berger - 0.5.1-14
- fix gcc-4.7 compilation problem

* Fri Jan 13 2012 Fedora Release Engineering <rel-eng@lists.fedoraproject.org> - 0.5.1-13
- Rebuilt for https://fedoraproject.org/wiki/Fedora_17_Mass_Rebuild

* Tue Dec 20 2011 Dan Horák <dan[at]danny.cz> - 0.5.1-12
- fix build on secondary arches

* Wed Nov 2 2011 Stefan Berger - 0.5.1-11
- added (lib)gmp as runtime dependency

* Sat Oct 8 2011 Stefan Berger - 0.5.1-10
- internal fixes; callback fixes

* Tue Aug 30 2011 Stefan Berger - 0.5.1-9
- new directory structure and build process

* Tue Jul 12 2011 Stefan Berger - 0.5.1-8
- added pkgconfig as build dependency
- enabling __powerpc__ build following Bz 728220

* Wed May 25 2011 Stefan Berger - 0.5.1-7
- increasing NVRAM area space to have enough room for certificates

* Wed May 25 2011 Stefan Berger - 0.5.1-6
- adding libtpms.pc pkg-config file

* Wed Apr 13 2011 Stefan Berger - 0.5.1-5
- adding BuildRequires for nss-softokn-freebl-static
- several libtpms-internal changes around state serialization and 
  deserialization
- fixes to libtpms makefile (makefile-libtpms)
- adding build_type to generate a debug or production build
- need nss-devel to have nss-config

* Tue Mar 08 2011 Stefan Berger - 0.5.1-4
- small fixes to libtpms makefile

* Fri Feb 25 2011 Stefan Berger - 0.5.1-3
- removing release from tar ball name
- Use {?_smp_mflags} for make rather than hardcoding it
- Fixing post and postun scripts; removing the scripts for devel package
- Fixing usage of defattr
- Adding version information into the changelog headers and spaces between the changelog entries
- Adding LICENSE, README and CHANGELOG file into tar ball and main rpm
- Removing clean section
- removed command to clean the build root
- adding library version to the libraries required for building and during
  runtime
- Extended Requires in devel package with {?_isa}

* Fri Feb 18 2011 Stefan Berger - 0.5.1-2
- make rpmlint happy by replacing tabs with spaces
- providing a valid URL for the tgz file
- release is now 2 -> 0.5.1-2

* Mon Jan 17 2011 Stefan Berger - 0.5.1-1
- Update version to 0.5.1

* Fri Jan 14 2011 Stefan Berger - 0.5.0-1
- Changes following Fedora review comments

* Thu Dec 2 2010 Stefan Berger
- Small tweaks after reading the FedoreCore packaging requirements

* Tue Nov 16 2010 Stefan Berger
- Created initial version of rpm spec files
- Version of library is now 0.5.0
- Debuginfo rpm is built but empty -- seems to be a known problem
  Check https://bugzilla.redhat.com/show_bug.cgi?id=209316
