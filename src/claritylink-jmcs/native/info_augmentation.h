#ifndef CLARITYLINK_JMCS_INFO_AUGMENTATION_H
#define CLARITYLINK_JMCS_INFO_AUGMENTATION_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Opaque CoreFoundation/CFLite objects. These are project shim callbacks, not
 * direct function-pointer casts to receiver wrappers. No receiver ABI is
 * encoded here. Any future adapter needs separate authorized evidence. Its
 * verified-retaining probes
 * must accept only callback-table identities proven to retain children; a
 * generic boolean or non-null check is insufficient. This component does not
 * discover or hook jmcs. */
typedef const void *CLCFTypeRef;
typedef void *CLCFMutableDictionaryRef;
typedef long CLCFIndex;

typedef struct CLCFAPI {
    CLCFMutableDictionaryRef (*dictionary_create_mutable)(
        CLCFIndex capacity, const void *key_callbacks,
        const void *value_callbacks);
    void (*dictionary_set_value)(CLCFMutableDictionaryRef dictionary,
                                 CLCFTypeRef key, CLCFTypeRef value);
    CLCFTypeRef (*dictionary_get_value)(CLCFTypeRef dictionary,
                                        CLCFTypeRef key);
    int (*is_array)(CLCFTypeRef value);
    int (*is_dictionary)(CLCFTypeRef value);
    /* True only for a string UUID equal to canonical_uuid, ASCII case-folded;
     * other identifier representations are false. */
    int (*uuid_equal)(CLCFTypeRef value, const char *canonical_uuid);
    CLCFIndex (*array_get_count)(CLCFTypeRef array);
    CLCFTypeRef (*array_get_value_at_index)(CLCFTypeRef array,
                                            CLCFIndex index);
    void *(*array_create_mutable)(CLCFIndex capacity,
                                  const void *array_callbacks);
    /* Returns nonzero on success. Failure must leave the array unchanged. */
    int (*array_append_value)(void *array, CLCFTypeRef value);
    CLCFTypeRef (*string_create_utf8)(const char *value);
    CLCFTypeRef (*number_create_i64)(int64_t value);
    int (*equal)(CLCFTypeRef left, CLCFTypeRef right);
    /* Recognizes canonical numeric 111 and the experimental string form "111". */
    int (*is_type111)(CLCFTypeRef value);
    int (*dictionary_callbacks_are_verified_retaining)(
        const void *key_callbacks, const void *value_callbacks);
    int (*array_callbacks_are_verified_retaining)(const void *array_callbacks);
    void (*release)(CLCFTypeRef value);
} CLCFAPI;

typedef enum CLInfoAugmentPolicy {
    CL_INFO_AUGMENT_POLICY_DISABLED = 0,
    CL_INFO_AUGMENT_POLICY_SYNTHETIC_TYPE111 = 1,
    /* Enables only the explicit receiver-owner factory interface. It does not
     * assert that a Honda production descriptor schema or callback exists. */
    CL_INFO_AUGMENT_POLICY_OWNER_DESCRIPTOR_FACTORY = 2,
    /* Concrete project-owned protocol-informed lab descriptor. It includes
     * pixel/physical geometry and ViewArea/SafeArea. This comparative shape
     * is not verified for Honda and is never a production adapter. */
    CL_INFO_AUGMENT_POLICY_LAB_OWNER_DESCRIPTOR = 3
} CLInfoAugmentPolicy;

typedef enum CLInfoCapabilityState {
    CL_INFO_CAPABILITY_UNNEGOTIATED = 0,
    CL_INFO_CAPABILITY_ALT_SCREEN_ACCEPTED = 1
} CLInfoCapabilityState;

typedef struct CLReceiverDisplayGeometry {
    int32_t physical_width_mm;
    int32_t physical_height_mm;
    int32_t logical_width_px;
    int32_t logical_height_px;
    int32_t presentation_x_px;
    int32_t presentation_y_px;
    int32_t presentation_width_px;
    int32_t presentation_height_px;
} CLReceiverDisplayGeometry;

typedef struct CLDisplayProfile {
    const char *uuid;
    const void *dictionary_key_callbacks;
    const void *dictionary_value_callbacks;
    const void *array_callbacks;
    /* Zero-initialized profiles are disabled. Synthetic candidate creation
     * and owner-factory handoff use separate explicit policies. Neither
     * policy defines a production runtime adapter. */
    CLInfoAugmentPolicy augmentation_policy;
    /* Server-info mutation is withheld unless the caller supplies accepted
     * altScreen state. This is a testable input contract, not session proof. */
    CLInfoCapabilityState capability_state;
} CLDisplayProfile;

static inline int cl_info_uuid_is_canonical(const char *value) {
    size_t i;
    if (!value) return 0;
    for (i = 0; i < 36; ++i) {
        const char c = value[i];
        if (!c) return 0;
        if (i == 8 || i == 13 || i == 18 || i == 23) {
            if (c != '-') return 0;
        } else if (!((c >= '0' && c <= '9') ||
                     (c >= 'a' && c <= 'f'))) {
            return 0;
        }
    }
    return value[36] == '\0' && value[14] >= '1' && value[14] <= '8' &&
           (value[19] == '8' || value[19] == '9' ||
            value[19] == 'a' || value[19] == 'b');
}

#define CL_INFO_MAX_EXISTING_DISPLAYS 8L

typedef enum CLInfoAugmentResult {
    CL_INFO_AUGMENT_OK = 0,
    CL_INFO_AUGMENT_INVALID_ARGUMENT = 1,
    CL_INFO_AUGMENT_INVALID_UUID = 2,
    CL_INFO_AUGMENT_DUPLICATE_AUXILIARY = 3,
    CL_INFO_AUGMENT_ALLOCATION_FAILED = 4,
    CL_INFO_AUGMENT_APPEND_FAILED = 5,
    CL_INFO_AUGMENT_DICTIONARY_FAILED = 6,
    CL_INFO_AUGMENT_DISABLED = 7,
    CL_INFO_AUGMENT_CAPABILITY_NOT_ACCEPTED = 8,
    CL_INFO_AUGMENT_STALE_SESSION = 9
} CLInfoAugmentResult;

/* Creates an independent, caller-owned Type111 candidate dictionary.
 * The only wire fields are type=111 and a caller-provided canonical lowercase
 * UUID string. This external-prior-art profile remains unverified for Honda.
 * Augmentation is disabled for zero-initialized profiles and requires the
 * explicit CL_INFO_AUGMENT_POLICY_SYNTHETIC_TYPE111 opt-in. This policy only
 * enables the offline model; it does not represent receiver authorization.
 * The caller must append only after all other prerequisites have succeeded,
 * and only into a container whose exact retaining callback table was verified.
 * The input array must remain immutable for the duration of this call. Counts
 * above CL_INFO_MAX_EXISTING_DISPLAYS (8) return INVALID_ARGUMENT. On failure,
 * *out_descriptor is NULL and no input object is modified. */
CLInfoAugmentResult cl_info_create_type111_candidate(
    const CLCFAPI *api, CLCFTypeRef existing_displays,
    const CLDisplayProfile *profile, CLCFMutableDictionaryRef *out_descriptor);

/* Creates a separate array that retains each original descriptor plus the
 * candidate. Requires a nonempty factory array, explicit accepted altScreen
 * state, and the synthetic-only policy. The factory array and descriptors
 * remain untouched and available for serialization fallback. The caller owns
 * the returned array. Production CFArrayAppendValue has no status return;
 * its adapter reports success after the call and cannot recover from
 * process-level OOM. The input must remain immutable throughout this call. */
CLInfoAugmentResult cl_info_create_augmented_displays(
    const CLCFAPI *api, CLCFTypeRef factory_displays,
    const CLDisplayProfile *profile, void **out_augmented_displays);

/* Lab companion boundary, not a receiver ABI. The session owner supplies
 * one live view and serializes access through consumption of the result.
 * Zero ends the session. Never reuse a generation for a new session or
 * changed configuration. The owner alone identifies the primary-bearing
 * array and binds the negotiated profile. Keep both immutable and alive
 * through return, even when a synchronous callback invalidates the view.
 * Keep the view storage alive too. The output slot must be independent
 * of all inputs. A captured copy of the view cannot report withdrawal.
 * This is an ownership check, not proof of authentication. */
typedef struct CLInfoSessionView {
    uint64_t generation;
    CLCFTypeRef displays;
    const CLDisplayProfile *profile;
} CLInfoSessionView;

struct CLReceiverDisplayOwnerContext;

/* Owner-created descriptor path. The owner factory returns one owned immutable
 * descriptor for this exact live generation. The validator is first called
 * with a NULL descriptor as an eligibility check, then with the produced
 * descriptor to verify role, distinct identity/geometry, live configuration
 * and session generation. The explicit owner-factory policy enables this
 * boundary only; the supplier schema and production authority remain external.
 * With CL_INFO_AUGMENT_POLICY_LAB_OWNER_DESCRIPTOR, both callbacks may instead
 * be NULL to select the concrete comparative lab builder in
 * receiver_display_state.c. That geometry-bearing comparative object is
 * laboratory behavior, not a Honda production descriptor. */
typedef CLInfoAugmentResult (*CLInfoOwnedDescriptorFactory)(
    const CLInfoSessionView *owner, uint64_t generation,
    CLCFTypeRef primary_displays, CLCFTypeRef *out_owned_descriptor);
typedef CLInfoAugmentResult (*CLInfoOwnedDescriptorValidator)(
    const CLInfoSessionView *owner, uint64_t generation,
    CLCFTypeRef primary_displays, CLCFTypeRef secondary_descriptor);

/* The request must name the exact owner array, not an equal copy. No
 * references escape on failure. On success the caller owns the independent
 * result and must discard it before releasing the session serialization
 * boundary. Leave the stock response untouched on all failures. */
CLInfoAugmentResult cl_info_copy_session_displays(
    const CLCFAPI *api, const CLInfoSessionView *owner,
    uint64_t generation, CLCFTypeRef request_displays, void **out_displays);

/* The owner must serialize this call and keep the view, configuration, primary
 * array and its descriptors immutable/alive through return, including any
 * synchronous callback. On success the caller owns the result and must discard
 * it before ending that serialization boundary. */
CLInfoAugmentResult cl_info_copy_session_displays_with_owner_descriptor(
    const CLCFAPI *api, const CLInfoSessionView *owner,
    uint64_t generation, CLCFTypeRef request_displays,
    CLInfoOwnedDescriptorFactory create_owner_descriptor,
    CLInfoOwnedDescriptorValidator validate_owner_descriptor,
    void **out_displays);

/* Context-aware evolution of the Campaign 63 symbol. The old symbol above
 * remains ABI-compatible and fails closed because it cannot safely recover a
 * receiver-state pointer from a bare profile. New source callers pass the
 * explicit context here. */
CLInfoAugmentResult cl_info_copy_session_displays_with_owner_context(
    const CLCFAPI *api, const CLInfoSessionView *owner,
    const struct CLReceiverDisplayOwnerContext *owner_context,
    uint64_t generation, CLCFTypeRef request_displays,
    CLInfoOwnedDescriptorFactory create_owner_descriptor,
    CLInfoOwnedDescriptorValidator validate_owner_descriptor,
    void **out_displays);

/* Serialized owner operation. Requires explicit registration and lab FPS.
 * copy_mutable returns an owned shallow mutable dictionary copy using the
 * profile's retaining tables. Keep stock and owner inputs immutable/alive
 * through consumption. On failure serialize only stock. Release success
 * before leaving the owner's serialization boundary. */
CLInfoAugmentResult cl_info_copy_lab_server_info(
    const CLCFAPI *api, const CLInfoSessionView *owner,
    const struct CLReceiverDisplayOwnerContext *context, uint64_t generation,
    CLCFTypeRef stock, CLCFMutableDictionaryRef (*copy_mutable)(CLCFTypeRef),
    void **out_info);

/* One explicit lab publication from a receiver that rebuilds its stock
 * objects for every request. The owner associates the live connection and
 * supplies a fresh zeroed display state plus the exact borrowed stock graph.
 * Keep inputs alive and serialize through selection for writing. Invalidate
 * the live view (generation = 0) on closure or withdrawal, never authorize
 * from a request, and never reuse a generation for a different connection.
 * No authority is inferred from object equality or encoder completion.
 *
 * encode must return an owned, detached data object releasable by api, or
 * NULL. Only that object escapes the call. The receiver owns framing and
 * delivery. On failure discard the candidate and retain the stock path. */
typedef struct CLInfoLabResponse {
    CLCFTypeRef stock;
    CLCFTypeRef primary_descriptor;
    CLReceiverDisplayGeometry geometry;
    int32_t fps;
    uint32_t supported;
    uint32_t accepted;
    CLCFMutableDictionaryRef (*copy_mutable)(CLCFTypeRef stock);
    CLCFTypeRef (*encode)(CLCFTypeRef response);
} CLInfoLabResponse;

CLInfoAugmentResult cl_info_encode_lab_response(
    const CLCFAPI *api, const CLInfoSessionView *owner,
    const struct CLReceiverDisplayOwnerContext *context, uint64_t generation,
    const CLInfoLabResponse *input, CLCFTypeRef *out_data);

/* Replaces the mutable server-info dictionary's "displays" value with a
 * separately owned array containing every original descriptor plus one
 * candidate. Requires explicit accepted altScreen state as well as the
 * synthetic-only policy; this state is not Honda session authority. The
 * caller must establish that the server-info dictionary uses
 * profile->dictionary callback tables; the replacement array uses
 * profile->array_callbacks. A retaining guard keeps the original array alive
 * through replacement verification and rollback. */
CLInfoAugmentResult cl_info_augment_server_info(
    const CLCFAPI *api, CLCFTypeRef mutable_server_info,
    const CLDisplayProfile *profile);

#ifdef __cplusplus
}
#endif

#endif
