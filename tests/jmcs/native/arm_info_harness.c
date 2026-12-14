#include <stdint.h>
#include <stddef.h>
#include "../../../src/claritylink-jmcs/native/info_augmentation.h"
#include "../../../src/claritylink-jmcs/native/receiver_display_state.h"

#ifndef CL_RECEIVER_JNI
/* Test-only ARM EABI support for compiler-lowered aggregate clears. The
 * freestanding Unicorn image intentionally links no Android runtime. */
__attribute__((optnone, noinline))
void __aeabi_memclr8(void *destination, size_t length) {
    volatile unsigned char *bytes = (volatile unsigned char *)destination;
    while (length != 0) {
        *bytes++ = 0;
        --length;
    }
}

__attribute__((optnone, noinline))
void *__aeabi_memcpy8(void *destination, const void *source, size_t length) {
    volatile unsigned char *out = (volatile unsigned char *)destination;
    const volatile unsigned char *in =
        (const volatile unsigned char *)source;
    size_t i;
    for (i = 0; i < length; ++i) out[i] = in[i];
    return destination;
}

#endif
enum { OBJ_ARRAY = 1, OBJ_DICTIONARY = 2, OBJ_STRING = 3, OBJ_NUMBER = 4 };
typedef struct TestObject TestObject;
struct TestObject {
    uint32_t kind;
    int32_t refs;
    int32_t alive;
    int64_t number;
    char string[40];
    uint32_t count;
    TestObject *keys[12];
    TestObject *values[12];
};

static TestObject pool[1024];
static uint32_t pool_used;
static int32_t live_objects;
static int32_t ownership_errors;
static int32_t allocation_number;
static int32_t fail_allocation_number;
static int32_t fail_append;
static int32_t dictionary_callbacks_enabled = 1;
static int32_t array_callbacks_enabled = 1;
static int32_t force_negative_count;
static int32_t append_calls;
static int32_t fail_append_at;
static int32_t fail_dictionary_set_at;
static int32_t dictionary_set_calls;
static TestObject primary;
static TestObject displays;
static TestObject *augmented;
static void *augmented_raw;
static TestObject factory_only;
static TestObject type_key;
static TestObject uuid_key;
static TestObject primary_identifier;
static TestObject *candidate_number;
static TestObject *candidate;
static void *candidate_raw;
static const char candidate_uuid[] = "abcdefab-cdef-4abc-8def-abcdefabcdef";

static void retain_object(TestObject *object) {
    if (object && object->alive) ++object->refs;
    else if (object) ++ownership_errors;
}

static void release_object(TestObject *object) {
    uint32_t i;
    if (!object) return;
    if (!object->alive || object->refs <= 0) { ++ownership_errors; return; }
    if (--object->refs != 0) return;
    object->alive = 0;
    --live_objects;
    if (object->kind == OBJ_DICTIONARY) {
        for (i = 0; i < object->count && i < 12u; ++i) {
            release_object(object->keys[i]);
            release_object(object->values[i]);
        }
    } else if (object->kind == OBJ_ARRAY) {
        for (i = 0; i < object->count && i < 12u; ++i)
            release_object(object->values[i]);
    }
}

static TestObject *allocate_object(uint32_t kind) {
    TestObject *object;
    ++allocation_number;
    if (fail_allocation_number == allocation_number || pool_used >= 1024u)
        return 0;
    object = &pool[pool_used++];
    object->kind = kind;
    object->refs = 1;
    object->alive = 1;
    ++live_objects;
    object->count = 0;
    object->number = 0;
    object->string[0] = '\0';
    return object;
}

static void *api_dictionary_create(long capacity, const void *keys,
                                   const void *values) {
    (void)capacity; (void)keys; (void)values;
    return allocate_object(OBJ_DICTIONARY);
}

static int api_equal(const void *left, const void *right);

static void api_dictionary_set(void *opaque, const void *key,
                               const void *value) {
    TestObject *dictionary = (TestObject *)opaque;
    uint32_t slot;
    ++dictionary_set_calls;
    if (dictionary_set_calls == fail_dictionary_set_at) return;
    for (slot = 0; slot < dictionary->count && slot < 12u; ++slot) {
        if (api_equal(dictionary->keys[slot], key)) {
            retain_object((TestObject *)value);
            release_object(dictionary->values[slot]);
            dictionary->values[slot] = (TestObject *)value;
            return;
        }
    }
    slot = dictionary->count++;
    if (slot >= 12u) return;
    dictionary->keys[slot] = (TestObject *)key;
    dictionary->values[slot] = (TestObject *)value;
    retain_object(dictionary->keys[slot]);
    retain_object(dictionary->values[slot]);
}

static const void *api_dictionary_get(const void *opaque, const void *key) {
    const TestObject *dictionary = (const TestObject *)opaque;
    uint32_t i;
    if (!dictionary || !dictionary->alive || !key) { ++ownership_errors; return 0; }
    for (i = 0; i < dictionary->count && i < 12u; ++i) {
        const TestObject *stored_key = dictionary->keys[i];
        if (stored_key->kind == OBJ_STRING && ((const TestObject *)key)->kind == OBJ_STRING) {
            uint32_t j = 0;
            while (stored_key->string[j] == ((const TestObject *)key)->string[j] &&
                   stored_key->string[j] != '\0') ++j;
            if (stored_key->string[j] == ((const TestObject *)key)->string[j])
                return dictionary->values[i];
        }
    }
    return 0;
}

static int api_is_array(const void *value) {
    return ((const TestObject *)value)->kind == OBJ_ARRAY;
}

static int api_is_dictionary(const void *value) {
    return ((const TestObject *)value)->kind == OBJ_DICTIONARY;
}

static int api_uuid_equal(const void *value, const char *canonical_uuid) {
    const TestObject *object = (const TestObject *)value;
    uint32_t i;
    if (!object || !object->alive || object->kind != OBJ_STRING) return 0;
    for (i = 0; i < 40u; ++i) {
        char a = object->string[i], b = canonical_uuid[i];
        if (a >= 'A' && a <= 'F') a = (char)(a - 'A' + 'a');
        if (b >= 'A' && b <= 'F') b = (char)(b - 'A' + 'a');
        if (a != b) return 0;
        if (!a) return 1;
    }
    return 0;
}

static long api_array_count(const void *value) {
    const TestObject *array = (const TestObject *)value;
    if (!array || !array->alive) { ++ownership_errors; return -1; }
    if (force_negative_count) return -1;
    return (long)array->count;
}

static void *api_array_create(long capacity, const void *callbacks) {
    (void)capacity; (void)callbacks;
    return allocate_object(OBJ_ARRAY);
}

static const void *api_array_value(const void *value, long index) {
    const TestObject *array = (const TestObject *)value;
    if (!array || !array->alive) { ++ownership_errors; return 0; }
    return index < 0 || (uint32_t)index >= array->count
        ? 0 : array->values[index];
}

static int api_array_append(void *opaque, const void *value) {
    TestObject *array = (TestObject *)opaque;
    ++append_calls;
    if (fail_append || append_calls == fail_append_at || array->count >= 4u)
        return 0;
    array->values[array->count++] = (TestObject *)value;
    retain_object(array->values[array->count - 1u]);
    return 1;
}

static const void *api_string(const char *value) {
    TestObject *object = allocate_object(OBJ_STRING);
    uint32_t i;
    if (!object || !value) return 0;
    for (i = 0; i < 39u; ++i) {
        object->string[i] = value[i];
        if (!value[i]) return object;
    }
    object->string[39] = '\0';
    return object;
}

static const void *api_number(int64_t value) {
    TestObject *object = allocate_object(OBJ_NUMBER);
    if (!object) return 0;
    object->number = value;
    return object;
}

static int api_is_type111(const void *value) {
    const TestObject *object = (const TestObject *)value;
    if (!object || !object->alive) { ++ownership_errors; return 0; }
    if (object->kind == OBJ_NUMBER) return object->number == 111;
    return object->kind == OBJ_STRING && object->string[0] == '1' &&
           object->string[1] == '1' && object->string[2] == '1' &&
           object->string[3] == '\0';
}

static int api_equal(const void *left, const void *right) {
    const TestObject *a = (const TestObject *)left;
    const TestObject *b = (const TestObject *)right;
    uint32_t i;
    if (!a || !b || !a->alive || !b->alive) { ++ownership_errors; return 0; }
    if (a->kind != b->kind) return 0;
    if (a->kind == OBJ_NUMBER) return a->number == b->number;
    if (a->kind == OBJ_STRING) {
        for (i = 0; i < 40u; ++i) {
            if (a->string[i] != b->string[i]) return 0;
            if (!a->string[i]) return 1;
        }
    }
    if (a->kind == OBJ_DICTIONARY && a->count == b->count && a->count <= 12u) {
        for (i = 0; i < a->count; ++i)
            if (api_dictionary_get(b, a->keys[i]) != a->values[i]) return 0;
        return 1;
    }
    return a == b;
}

static int api_dictionary_callbacks_retain(const void *keys, const void *values) {
    return dictionary_callbacks_enabled && keys == (const void *)1 && values == (const void *)1;
}

static int api_array_callbacks_retain(const void *callbacks) {
    return array_callbacks_enabled && callbacks == (const void *)1;
}

static void api_release(const void *value) {
    release_object((TestObject *)value);
}

static const CLCFAPI api = {
    api_dictionary_create, api_dictionary_set, api_dictionary_get,
    api_is_array, api_is_dictionary, api_uuid_equal,
    api_array_count, api_array_value,
    api_array_create, api_array_append, api_string, api_number, api_equal,
    api_is_type111,
    api_dictionary_callbacks_retain, api_array_callbacks_retain, api_release
};

static int32_t run_append_success(void) {
    CLDisplayProfile profile = { candidate_uuid, (const void *)1,
                                 (const void *)1, (const void *)1,
                                 CL_INFO_AUGMENT_POLICY_SYNTHETIC_TYPE111,
                                 CL_INFO_CAPABILITY_ALT_SCREEN_ACCEPTED };
    CLInfoAugmentResult result;
    allocation_number = 0;
    fail_allocation_number = 0;
    fail_append = 0;
    append_calls = 0;
    fail_append_at = 0;
    fail_dictionary_set_at = 0;
    dictionary_set_calls = 0;
    pool_used = 0;
    live_objects = 0;
    ownership_errors = 0;
    primary.kind = OBJ_DICTIONARY;
    primary.refs = 1; primary.alive = 1;
    primary.count = 1;
    type_key.kind = OBJ_STRING; type_key.refs = 1; type_key.alive = 1;
    type_key.string[0] = 't'; type_key.string[1] = 'y';
    type_key.string[2] = 'p'; type_key.string[3] = 'e';
    type_key.string[4] = '\0';
    uuid_key.kind = OBJ_STRING; uuid_key.refs = 1; uuid_key.alive = 1;
    uuid_key.string[0] = 'u'; uuid_key.string[1] = 'u';
    uuid_key.string[2] = 'i'; uuid_key.string[3] = 'd';
    uuid_key.string[4] = '\0';
    primary_identifier.kind = OBJ_NUMBER; primary_identifier.refs = 1;
    primary_identifier.alive = 1;
    primary_identifier.number = 0x5eed;
    primary.keys[0] = &uuid_key;
    primary.values[0] = &primary_identifier;
    displays.kind = OBJ_ARRAY; displays.refs = 1; displays.alive = 1;
    displays.count = 1;
    retain_object(&primary);
    retain_object(&uuid_key);
    retain_object(&primary_identifier);
    displays.values[0] = &primary;
    augmented_raw = 0;
    {
        CLInfoSessionView owner = {((uint64_t)1 << 32) + 1, &displays, &profile};
        result = cl_info_copy_session_displays(&api, &owner, 1, &displays,
                                               &augmented_raw);
        if (result != CL_INFO_AUGMENT_STALE_SESSION || augmented_raw || pool_used)
            return 51;
        result = cl_info_copy_session_displays(&api, &owner, owner.generation,
                                               &displays, &augmented_raw);
    }
    augmented = (TestObject *)augmented_raw;
    if (result != CL_INFO_AUGMENT_OK || !augmented || augmented->count != 2u)
        return 1;
    if (displays.count != 1u || augmented->values[0] != &primary ||
        primary_identifier.number != 0x5eed ||
        primary_identifier.kind != OBJ_NUMBER) return 2;
    candidate = augmented->values[1];
    if (!candidate || candidate->kind != OBJ_DICTIONARY || candidate->count != 2u)
        return 3;
    candidate_number = (TestObject *)api_dictionary_get(candidate, (const void *)&type_key);
    if (!candidate_number || !candidate_number->alive ||
        candidate_number->kind != OBJ_NUMBER ||
        candidate_number->number != 111)
        return 4;
    return 0;
}

static void *copy_info(const void *stock) {
    const TestObject *source = (const TestObject *)stock;
    TestObject *copy = allocate_object(OBJ_DICTIONARY);
    uint32_t i;
    if (copy)
        for (i = 0; i < source->count; ++i)
            api_dictionary_set(copy, source->keys[i], source->values[i]);
    return copy;
}

/* ARM has no host CF encoder. Return an owned count only to check the
 * callback boundary and cleanup. Actual bytes are checked on the host. */
#ifdef CL_LAB_JNI
static int reject_export;
static int export_response(const TestObject *response);
#endif
static const void *encode_display_count(const void *response) {
    const void *key = api_string("displays");
    const TestObject *list = (const TestObject *)api_dictionary_get(response, key);
    api_release(key);
#ifdef CL_LAB_JNI
    if (!export_response(response)) return 0;
#endif
    return list && list->kind == OBJ_ARRAY ? api_number(list->count) : 0;
}

/* Only the directly linked ARM lab has this offline API. The shared
 * receiver proof intentionally keeps its existing export list. */
#ifdef CL_TEST_OFFLINE_DESCRIPTOR
/* The draft has no external aliases. Its release leaves this fixture as
 * the sole owner of every child. Only const reads follow the handoff. */
static CLCFTypeRef snapshot_fixture(CLCFTypeRef draft) {
    const TestObject *source = draft;
    TestObject *copy = allocate_object(OBJ_DICTIONARY);
    if (!copy) return 0;
    for (uint32_t i = 0; i < source->count; ++i)
        api_dictionary_set(copy, source->keys[i], source->values[i]);
    return copy;
}
#endif

static int32_t run_lab_owner_descriptor(void) {
    const uint64_t generation = ((uint64_t)1 << 32) + 65;
    const uint64_t replacement_generation = generation + 1;
    CLReceiverDisplayState state = {0};
    CLReceiverDisplayOwnerContext context = {0};
    CLInfoSessionView owner;
    CLReceiverDisplayGeometry geometry = {100, 60, 800, 480, 80, 40, 640, 400};
    TestObject primary_display, primary_array;
    TestObject primary_uuid_key, primary_uuid;
    TestObject type_key, uuid_key, width_key, height_key;
    TestObject physical_width_key, physical_height_key, initial_area_key;
    TestObject view_areas_key, safe_area_key, origin_x_key, origin_y_key;
    TestObject *output, *descriptor, *field;
    TestObject *first_descriptor;
    void *out = 0;
    int32_t status;

    pool_used = 0;
    live_objects = 0;
    ownership_errors = 0;
    allocation_number = 0;
    fail_allocation_number = 0;
    fail_dictionary_set_at = 0;
    dictionary_set_calls = 0;
    fail_append = 0;
    fail_append_at = 0;
    append_calls = 0;
    force_negative_count = 0;
    dictionary_callbacks_enabled = 1;
    array_callbacks_enabled = 1;

    primary_display.kind = OBJ_DICTIONARY;
    primary_display.refs = 1;
    primary_display.alive = 1;
    primary_display.count = 0;
    primary_uuid_key = (TestObject){0};
    primary_uuid_key.kind = OBJ_STRING;
    primary_uuid_key.refs = 1;
    primary_uuid_key.alive = 1;
    primary_uuid_key.string[0] = 'u';
    primary_uuid_key.string[1] = 'u';
    primary_uuid_key.string[2] = 'i';
    primary_uuid_key.string[3] = 'd';
    primary_uuid_key.string[4] = '\0';
    primary_uuid = (TestObject){0};
    primary_uuid.kind = OBJ_STRING;
    primary_uuid.refs = 1;
    primary_uuid.alive = 1;
    {
        const char value[] = "12345678-1234-4234-8234-123456789abc";
        uint32_t i;
        for (i = 0; i < sizeof(value); ++i) primary_uuid.string[i] = value[i];
    }
    primary_display.count = 1;
    primary_display.keys[0] = &primary_uuid_key;
    primary_display.values[0] = &primary_uuid;
    primary_array.kind = OBJ_ARRAY;
    primary_array.refs = 1;
    primary_array.alive = 1;
    primary_array.count = 1;
    primary_array.values[0] = &primary_display;
    type_key = (TestObject){0};
    uuid_key = (TestObject){0};
    width_key = (TestObject){0};
    height_key = (TestObject){0};
    physical_width_key = (TestObject){0};
    physical_height_key = (TestObject){0};
    initial_area_key = (TestObject){0};
    view_areas_key = (TestObject){0};
    safe_area_key = (TestObject){0};
    origin_x_key = (TestObject){0};
    origin_y_key = (TestObject){0};
    {
        TestObject *keys[] = {&type_key, &uuid_key, &width_key, &height_key,
            &physical_width_key, &physical_height_key, &initial_area_key,
            &view_areas_key, &safe_area_key, &origin_x_key, &origin_y_key};
        const char *names[] = {"type", "uuid", "widthPixels", "heightPixels",
            "widthPhysical", "heightPhysical", "initialViewArea", "viewAreas",
            "safeArea", "originXPixels", "originYPixels"};
        uint32_t i, j;
        for (i = 0; i < 11; ++i) {
            keys[i]->kind = OBJ_STRING;
            keys[i]->refs = 1;
            keys[i]->alive = 1;
            for (j = 0; j < sizeof(keys[i]->string) - 1u && names[i][j]; ++j)
                keys[i]->string[j] = names[i][j];
            keys[i]->string[j] = '\0';
        }
    }
    retain_object(&primary_display);

    context.profile.uuid = candidate_uuid;
    context.profile.dictionary_key_callbacks = (const void *)1;
    context.profile.dictionary_value_callbacks = (const void *)1;
    context.profile.array_callbacks = (const void *)1;
    context.profile.augmentation_policy =
        CL_INFO_AUGMENT_POLICY_LAB_OWNER_DESCRIPTOR;
#ifdef CL_TEST_OFFLINE_DESCRIPTOR
    CLCFTypeRef snapshot = 0;
    if (cl_lab_copy_validated_descriptor(&api, &primary_array, &context.profile,
            &geometry, 30, snapshot_fixture, &snapshot) != CL_RECEIVER_DISPLAY_OK ||
        !snapshot || state.secondary_descriptor || primary_array.count != 1u)
        return 301;
    api_release(snapshot);
    if (live_objects || ownership_errors) return 302;
#endif

    context.profile.capability_state = CL_INFO_CAPABILITY_ALT_SCREEN_ACCEPTED;
    context.state = &state;
    owner.generation = generation;
    owner.displays = &primary_array;
    owner.profile = &context.profile;

    if (cl_receiver_display_state_init(&state) != CL_RECEIVER_DISPLAY_OK ||
        cl_receiver_display_begin_session(&state, &api, generation,
            &primary_array, &primary_display, &context.profile) !=
            CL_RECEIVER_DISPLAY_OK ||
        cl_receiver_display_set_lab_max_fps(&state, generation, 30) !=
            CL_RECEIVER_DISPLAY_OK ||
        cl_receiver_display_set_geometry(&state, generation,
            &(CLReceiverDisplayGeometry){1000, 1000, 4096, 4097, 0, 0, 4096, 4096}) !=
            CL_RECEIVER_DISPLAY_INVALID_GEOMETRY || state.geometry_initialized ||
        cl_receiver_display_set_geometry(&state, generation, &geometry) !=
            CL_RECEIVER_DISPLAY_OK ||
        cl_receiver_display_set_capabilities(&state, generation,
            CL_RECEIVER_CAP_ALT_SCREEN, CL_RECEIVER_CAP_ALT_SCREEN) !=
            CL_RECEIVER_DISPLAY_OK)
        return 201;

    status = cl_info_copy_session_displays_with_owner_context(&api, &owner,
        &context, generation, &primary_array, 0, 0, &out);
    output = (TestObject *)out;
    if (status != CL_INFO_AUGMENT_OK || !output || output->count != 2u ||
        output->values[0] != &primary_display ||
        state.primary_descriptor != &primary_display ||
        state.secondary_descriptor != output->values[1])
        return 202;
    descriptor = (TestObject *)state.secondary_descriptor;
    first_descriptor = descriptor;
    {
        const void *key = api_string("maxFPS");
        field = (TestObject *)api_dictionary_get(descriptor, key);
        if (!field || field->kind != OBJ_NUMBER || field->number != 30) return 228;
        api_release(key);
    }
    if (!descriptor || descriptor->kind != OBJ_DICTIONARY || descriptor->count != 9u)
        return 203;
    field = (TestObject *)api_dictionary_get(descriptor, &type_key);
    if (!field || field->kind != OBJ_NUMBER || field->number != 111)
        return 204;
    field = (TestObject *)api_dictionary_get(descriptor, &uuid_key);
    if (!field || field->kind != OBJ_STRING ||
        field == &primary_uuid || !api_uuid_equal(field, candidate_uuid))
        return 207;
    field = (TestObject *)api_dictionary_get(descriptor, &width_key);
    if (!field || field->kind != OBJ_NUMBER || field->number != 800) return 208;
    field = (TestObject *)api_dictionary_get(descriptor, &height_key);
    if (!field || field->kind != OBJ_NUMBER || field->number != 480) return 209;
    field = (TestObject *)api_dictionary_get(descriptor, &physical_width_key);
    if (!field || field->kind != OBJ_NUMBER || field->number != 100) return 217;
    field = (TestObject *)api_dictionary_get(descriptor, &physical_height_key);
    if (!field || field->kind != OBJ_NUMBER || field->number != 60) return 218;
    field = (TestObject *)api_dictionary_get(descriptor, &initial_area_key);
    if (!field || field->kind != OBJ_NUMBER || field->number != 0) return 219;
    field = (TestObject *)api_dictionary_get(descriptor, &view_areas_key);
    if (!field || field->kind != OBJ_ARRAY || field->count != 1u) return 220;
    {
        TestObject *area = field->values[0];
        TestObject *safe = (TestObject *)api_dictionary_get(area, &safe_area_key);
        TestObject *number;
        if (!area || area->kind != OBJ_DICTIONARY || !safe ||
            safe->kind != OBJ_DICTIONARY) return 221;
        number = (TestObject *)api_dictionary_get(area, &origin_x_key);
        if (!number || number->kind != OBJ_NUMBER || number->number != 0) return 222;
        number = (TestObject *)api_dictionary_get(area, &origin_y_key);
        if (!number || number->kind != OBJ_NUMBER || number->number != 0) return 223;
        number = (TestObject *)api_dictionary_get(area, &width_key);
        if (!number || number->kind != OBJ_NUMBER || number->number != 800) return 228;
        number = (TestObject *)api_dictionary_get(area, &height_key);
        if (!number || number->kind != OBJ_NUMBER || number->number != 480) return 229;
        number = (TestObject *)api_dictionary_get(safe, &origin_x_key);
        if (!number || number->kind != OBJ_NUMBER || number->number != 80) return 224;
        number = (TestObject *)api_dictionary_get(safe, &origin_y_key);
        if (!number || number->kind != OBJ_NUMBER || number->number != 40) return 225;
        number = (TestObject *)api_dictionary_get(safe, &width_key);
        if (!number || number->kind != OBJ_NUMBER || number->number != 640) return 226;
        number = (TestObject *)api_dictionary_get(safe, &height_key);
        if (!number || number->kind != OBJ_NUMBER || number->number != 400) return 227;
    }
    api_release(output);

    {
        TestObject *stock = allocate_object(OBJ_DICTIONARY);
        const void *key = api_string("displays");
        void *response = 0;
        api_dictionary_set(stock, key, &primary_array);
        status = cl_info_copy_lab_server_info(&api, &owner, &context,
            generation, stock, copy_info, &response);
        if (status != CL_INFO_AUGMENT_OK || !response ||
            api_dictionary_get(stock, key) != &primary_array) return 229;
        output = (TestObject *)api_dictionary_get(response, key);
        if (!output || output->count != 2u || output->values[0] != &primary_display ||
            output->values[1] != descriptor) return 230;
        api_release(response);
        api_release(stock);
        api_release(key);
    }

    /* A capability withdrawal must make another advertisement ineligible;
     * the caller retains the untouched stock primary array for fallback. */
    if (cl_receiver_display_set_capabilities(&state, generation,
            CL_RECEIVER_CAP_ALT_SCREEN, 0) != CL_RECEIVER_DISPLAY_OK ||
        state.primary_displays != &primary_array ||
        state.primary_descriptor != &primary_display ||
        primary_array.count != 1u || primary_array.values[0] != &primary_display)
        return 210;
    out = 0;
    status = cl_info_copy_session_displays_with_owner_context(&api, &owner,
        &context, generation, &primary_array, 0, 0, &out);
    if (status != CL_INFO_AUGMENT_CAPABILITY_NOT_ACCEPTED || out ||
        primary_array.count != 1u || primary_array.values[0] != &primary_display)
        return 211;
    if (cl_receiver_display_withdraw_secondary(&state, &api, generation) !=
            CL_RECEIVER_DISPLAY_OK || state.secondary_descriptor ||
        state.primary_descriptor != &primary_display || live_objects != 0 ||
        ownership_errors != 0)
        return 205;
    if (cl_receiver_display_end_session(&state, &api, generation) !=
            CL_RECEIVER_DISPLAY_OK)
        return 206;

    /* Replace the terminated session and prove that the old generation cannot
     * publish through the same callback table or primary array. */
    if (cl_receiver_display_begin_session(&state, &api, replacement_generation,
            &primary_array, &primary_display, &context.profile) !=
            CL_RECEIVER_DISPLAY_OK ||
        cl_receiver_display_set_lab_max_fps(&state, replacement_generation, 30) !=
            CL_RECEIVER_DISPLAY_OK ||
        cl_receiver_display_set_geometry(&state, replacement_generation,
            &geometry) != CL_RECEIVER_DISPLAY_OK ||
        cl_receiver_display_set_capabilities(&state, replacement_generation,
            CL_RECEIVER_CAP_ALT_SCREEN, CL_RECEIVER_CAP_ALT_SCREEN) !=
            CL_RECEIVER_DISPLAY_OK)
        return 212;
    {
        CLInfoSessionView stale_owner = {generation, &primary_array,
                                         &context.profile};
        out = 0;
        status = cl_info_copy_session_displays_with_owner_context(&api,
            &stale_owner, &context, generation, &primary_array, 0, 0, &out);
        if (status != CL_INFO_AUGMENT_STALE_SESSION || out) return 213;
    }
    owner.generation = replacement_generation;
    out = 0;
    status = cl_info_copy_session_displays_with_owner_context(&api, &owner,
        &context, replacement_generation, &primary_array, 0, 0, &out);
    output = (TestObject *)out;
    if (status != CL_INFO_AUGMENT_OK || !output || output->count != 2u ||
        output->values[0] != &primary_display ||
        state.primary_descriptor != &primary_display ||
        state.secondary_descriptor != output->values[1] ||
        state.secondary_descriptor == first_descriptor)
        return 214;
    if (cl_receiver_display_end_session(&state, &api, replacement_generation) !=
            CL_RECEIVER_DISPLAY_OK || state.secondary_descriptor ||
        state.lifecycle != CL_RECEIVER_DISPLAY_TERMINATED ||
        state.primary_descriptor || state.primary_displays || state.profile)
        return 215;
    api_release(output);
    if (live_objects != 0 || ownership_errors != 0) return 216;

    /* The next publication uses owner-borrowed storage from one request.
     * No session pointer or persistent display array is passed into the DSO. */
    {
        CLReceiverDisplayState scoped = {0};
        const void *key = api_string("displays");
        TestObject *stock = allocate_object(OBJ_DICTIONARY);
        const void *data = 0;
        CLInfoLabResponse input = {stock, &primary_display, geometry, 30,
            CL_RECEIVER_CAP_ALT_SCREEN, 0, copy_info, encode_display_count};
        context.state = &scoped;
        api_dictionary_set(stock, key, &primary_array);
        if (cl_info_encode_lab_response(&api, &owner, &context, generation,
                &input, &data) != CL_INFO_AUGMENT_STALE_SESSION || data) return 231;
        if (cl_info_encode_lab_response(&api, &owner, &context, replacement_generation,
                &input, &data) != CL_INFO_AUGMENT_CAPABILITY_NOT_ACCEPTED || data)
            return 232;
        input.supported = 0;
        input.accepted = CL_RECEIVER_CAP_ALT_SCREEN;
        if (cl_info_encode_lab_response(&api, &owner, &context, replacement_generation,
                &input, &data) != CL_INFO_AUGMENT_CAPABILITY_NOT_ACCEPTED || data)
            return 236;
        scoped = (CLReceiverDisplayState){0};
        input.supported = CL_RECEIVER_CAP_ALT_SCREEN;
        context.profile.uuid = primary_uuid.string;
        if (cl_info_encode_lab_response(&api, &owner, &context, replacement_generation,
                &input, &data) != CL_INFO_AUGMENT_DUPLICATE_AUXILIARY || data)
            return 237;
        scoped = (CLReceiverDisplayState){0};
        context.profile.uuid = candidate_uuid;
        input.accepted = CL_RECEIVER_CAP_ALT_SCREEN;
        primary_display.count = 0;
        if (cl_info_encode_lab_response(&api, &owner, &context, replacement_generation,
                &input, &data) != CL_INFO_AUGMENT_INVALID_ARGUMENT || data ||
            scoped.receiver_initialized || scoped.secondary_descriptor)
            return 238;
        primary_display.count = 1;
        scoped = (CLReceiverDisplayState){0};
        status = cl_info_encode_lab_response(&api, &owner, &context, replacement_generation,
                                             &input, &data);
#ifdef CL_LAB_JNI
        if (reject_export) {
            if (status != CL_INFO_AUGMENT_DICTIONARY_FAILED || data) return 235;
        } else
#endif
        if (status != CL_INFO_AUGMENT_OK || !data ||
            ((const TestObject *)data)->number != 2) return 233;
        if (primary_array.count != 1u ||
            primary_array.values[0] != &primary_display ||
            scoped.lifecycle != CL_RECEIVER_DISPLAY_TERMINATED ||
            scoped.primary_displays || scoped.secondary_descriptor ||
            scoped.receiver_initialized) return 233;
        if (data) api_release(data);
        api_release(stock);
        api_release(key);
        if (live_objects != 0 || ownership_errors != 0) return 234;
    }
    return 0;
}

int32_t cl_native_lab_producer_test_entry(void) {
    return run_lab_owner_descriptor();
}

int32_t cl_native_info_test_entry(void) {
    CLDisplayProfile profile = { candidate_uuid, (const void *)1,
                                 (const void *)1, (const void *)1,
                                 CL_INFO_AUGMENT_POLICY_SYNTHETIC_TYPE111,
                                 CL_INFO_CAPABILITY_ALT_SCREEN_ACCEPTED };
    CLInfoAugmentResult result;
    int32_t failure_at;
    int32_t baseline_live;
    int32_t status = run_append_success();
    if (status) return status;

    baseline_live = live_objects;
    allocation_number = 0;
    {
        TestObject *existing_uuid = (TestObject *)api_dictionary_get(
            augmented->values[1], &uuid_key);
        uint32_t i;
        if (!existing_uuid || !existing_uuid->alive) return 5;
        for (i = 0; i < 36u; ++i) {
            if (existing_uuid->string[i] >= 'a' && existing_uuid->string[i] <= 'f')
                existing_uuid->string[i] = (char)(existing_uuid->string[i] - 'a' + 'A');
        }
    }
    result = cl_info_create_type111_candidate(&api, augmented, &profile,
                                               &candidate_raw);
    if (result != CL_INFO_AUGMENT_DUPLICATE_AUXILIARY || candidate_raw) return 6;
    release_object(augmented);
    augmented = 0;
    displays.count = 1;
    if (live_objects != 0) return 7;

    dictionary_callbacks_enabled = 0;
    result = cl_info_create_type111_candidate(&api, &displays, &profile,
                                               &candidate_raw);
    if (result != CL_INFO_AUGMENT_INVALID_ARGUMENT || candidate_raw) return 15;
    dictionary_callbacks_enabled = 1;
    array_callbacks_enabled = 0;
    augmented_raw = 0;
    result = cl_info_create_augmented_displays(&api, &displays, &profile,
                                                &augmented_raw);
    if (result != CL_INFO_AUGMENT_INVALID_ARGUMENT || augmented_raw) return 18;
    array_callbacks_enabled = 1;
    if (cl_info_create_type111_candidate(0, &displays, &profile,
                                         &candidate_raw) != CL_INFO_AUGMENT_INVALID_ARGUMENT ||
        candidate_raw) return 19;
    if (cl_info_create_type111_candidate(&api, &displays, 0,
                                         &candidate_raw) != CL_INFO_AUGMENT_INVALID_ARGUMENT ||
        candidate_raw) return 20;
    force_negative_count = 1;
    result = cl_info_create_type111_candidate(&api, &displays, &profile,
                                               &candidate_raw);
    force_negative_count = 0;
    if (result != CL_INFO_AUGMENT_INVALID_ARGUMENT || candidate_raw) return 21;
    {
        TestObject malformed, malformed_array;
        malformed.kind = OBJ_NUMBER; malformed.alive = 1; malformed.refs = 1;
        malformed.number = 55; malformed_array.kind = OBJ_ARRAY;
        malformed_array.alive = 1; malformed_array.refs = 1;
        malformed_array.count = 1; malformed_array.values[0] = &malformed;
        result = cl_info_create_type111_candidate(&api, &malformed_array,
                                                   &profile, &candidate_raw);
        if (result != CL_INFO_AUGMENT_INVALID_ARGUMENT || candidate_raw) return 22;
    }
    profile.uuid = "invalid";
    result = cl_info_create_type111_candidate(&api, &displays, &profile,
                                               &candidate_raw);
    if (result != CL_INFO_AUGMENT_INVALID_UUID || candidate_raw) return 16;
    profile.uuid = candidate_uuid;
    factory_only.kind = OBJ_ARRAY; factory_only.refs = 1; factory_only.alive = 1;
    factory_only.count = 1;
    retain_object(&primary);
    factory_only.values[0] = &primary;
    baseline_live = live_objects;
    {
        TestObject over_limit;
        over_limit.kind = OBJ_ARRAY; over_limit.count = 9u;
        over_limit.alive = 1; over_limit.refs = 1;
        result = cl_info_create_type111_candidate(&api, &over_limit, &profile,
                                                   &candidate_raw);
        if (result != CL_INFO_AUGMENT_INVALID_ARGUMENT || candidate_raw) return 17;
    }
    {
        TestObject type_string, other_uuid, typed_descriptor, typed_array;
        type_string.kind = OBJ_STRING; type_string.refs = 1; type_string.alive = 1;
        type_string.string[0] = '1'; type_string.string[1] = '1';
        type_string.string[2] = '1'; type_string.string[3] = '\0';
        other_uuid.kind = OBJ_STRING; other_uuid.refs = 1; other_uuid.alive = 1;
        {
            const char value[] = "12345678-1234-4234-8234-123456789abc";
            uint32_t i;
            for (i = 0; i < sizeof(value); ++i) other_uuid.string[i] = value[i];
        }
        typed_descriptor.kind = OBJ_DICTIONARY; typed_descriptor.refs = 1;
        typed_descriptor.alive = 1; typed_descriptor.count = 2;
        typed_descriptor.keys[0] = &uuid_key; typed_descriptor.values[0] = &other_uuid;
        typed_descriptor.keys[1] = &type_key; typed_descriptor.values[1] = &type_string;
        typed_array.kind = OBJ_ARRAY; typed_array.refs = 1; typed_array.alive = 1;
        typed_array.count = 1; typed_array.values[0] = &typed_descriptor;
        result = cl_info_create_type111_candidate(&api, &typed_array, &profile,
                                                   &candidate_raw);
        if (result != CL_INFO_AUGMENT_DUPLICATE_AUXILIARY || candidate_raw) return 23;
    }
    for (failure_at = 1; failure_at <= 6; ++failure_at) {
        allocation_number = 0;
        fail_allocation_number = failure_at;
        augmented_raw = 0;
        result = cl_info_create_augmented_displays(&api, &factory_only,
                                                    &profile, &augmented_raw);
        if (result != CL_INFO_AUGMENT_ALLOCATION_FAILED) return 100 + failure_at;
        if (augmented_raw) return 110 + failure_at;
        if (factory_only.count != 1u) return 120 + failure_at;
        if (live_objects != baseline_live) return 130 + failure_at;
    }

    allocation_number = 0;
    fail_allocation_number = 0;
    dictionary_set_calls = 0;
    fail_dictionary_set_at = 1;
    result = cl_info_create_type111_candidate(&api, &factory_only, &profile,
                                               &candidate_raw);
    if (result != CL_INFO_AUGMENT_DICTIONARY_FAILED || candidate_raw ||
        factory_only.count != 1u || live_objects != baseline_live) return 9;
    dictionary_set_calls = 0;
    fail_dictionary_set_at = 2;
    result = cl_info_create_type111_candidate(&api, &factory_only, &profile,
                                               &candidate_raw);
    fail_dictionary_set_at = 0;
    if (result != CL_INFO_AUGMENT_DICTIONARY_FAILED || candidate_raw ||
        factory_only.count != 1u || live_objects != baseline_live) return 10;

    append_calls = 0;
    fail_append = 1;
    augmented_raw = 0;
    result = cl_info_create_augmented_displays(&api, &factory_only, &profile,
                                                &augmented_raw);
    fail_append = 0;
    if (result != CL_INFO_AUGMENT_APPEND_FAILED || augmented_raw ||
        factory_only.count != 1u || live_objects != baseline_live) return 24;

    append_calls = 0;
    fail_append_at = 2;
    augmented_raw = 0;
    result = cl_info_create_augmented_displays(&api, &factory_only, &profile,
                                                &augmented_raw);
    fail_append_at = 0;
    if (result != CL_INFO_AUGMENT_APPEND_FAILED || augmented_raw ||
        factory_only.count != 1u || live_objects != baseline_live) return 11;

    append_calls = 0;
    augmented_raw = 0;
    result = cl_info_create_augmented_displays(&api, &factory_only, &profile,
                                                &augmented_raw);
    augmented = (TestObject *)augmented_raw;
    if (result != CL_INFO_AUGMENT_OK || !augmented || augmented->count != 2u)
        return 12;
    release_object(augmented);
    augmented = 0;
    if (live_objects != baseline_live || factory_only.count != 1u) return 13;
    if (ownership_errors != 0) return 14;
    status = run_lab_owner_descriptor();
    if (status) return status;
    return 0;
}

#ifdef CL_RECEIVER_JNI
#include <jni.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

/* Single Dalvik lab owner. Reuse the ARM fixture pool and callback table.
 * Borrowed primary storage must outlive every JNI call in a generation. */
static CLReceiverDisplayState receiver;
static CLDisplayProfile profile = {
    candidate_uuid, (void *)1, (void *)1, (void *)1,
    CL_INFO_AUGMENT_POLICY_LAB_OWNER_DESCRIPTOR, CL_INFO_CAPABILITY_ALT_SCREEN_ACCEPTED
};
static TestObject pixel_width, pixel_height, width_name, height_name;

#define LAB(name) Java_org_claritylink_lab_ReceiverLifecycleKt_##name
JNIEXPORT jint JNICALL LAB(beginDisplay)(JNIEnv *env, jclass cls, jlong gen,
        jint width, jint height, jboolean duplicate) {
    if (receiver.receiver_initialized || live_objects || ownership_errors ||
        gen <= 0 || width <= 0 || height <= 0) return -1;
    pool_used = allocation_number = 0;
    uuid_key = (TestObject){OBJ_STRING, 1, 1, 0, "uuid"};
    primary_identifier = (TestObject){OBJ_STRING, 1, 1, 0,
        "12345678-1234-4234-8234-123456789abc"};
    if (duplicate) strcpy(primary_identifier.string, candidate_uuid);
    width_name = (TestObject){OBJ_STRING, 1, 1, 0, "widthPixels"};
    height_name = (TestObject){OBJ_STRING, 1, 1, 0, "heightPixels"};
    pixel_width = (TestObject){OBJ_NUMBER, 1, 1, width};
    pixel_height = (TestObject){OBJ_NUMBER, 1, 1, height};
    primary = (TestObject){OBJ_DICTIONARY, 1, 1};
    primary.count = 3;
    primary.keys[0] = &uuid_key;
    primary.keys[1] = &width_name;
    primary.keys[2] = &height_name;
    primary.values[0] = &primary_identifier;
    primary.values[1] = &pixel_width;
    primary.values[2] = &pixel_height;
    displays = (TestObject){OBJ_ARRAY, 1, 1};
    displays.count = 1;
    displays.values[0] = &primary;
    if (cl_receiver_display_state_init(&receiver)) return -2;
    return cl_receiver_display_begin_session(&receiver, &api, gen, &displays, &primary, &profile);
}

JNIEXPORT jint JNICALL LAB(addDisplay)(JNIEnv *env, jclass cls, jlong gen,
        jint w, jint h, jint mmw, jint mmh, jint fps, jboolean fail) {
    CLReceiverDisplayGeometry geometry = {mmw, mmh, w, h, 0, 0, w, h};
    CLInfoSessionView view = {gen, &displays, &profile};
    int result = cl_receiver_display_set_geometry(&receiver, gen, &geometry);
    if (result) return result;
    if (cl_receiver_display_set_lab_max_fps(&receiver, gen, fps) ||
        cl_receiver_display_set_capabilities(&receiver, gen,
            CL_RECEIVER_CAP_ALT_SCREEN, CL_RECEIVER_CAP_ALT_SCREEN)) return -1;
    fail_allocation_number = fail ? allocation_number + 1 : 0;
    result = cl_receiver_display_register_secondary(&receiver, &api, &view, gen, NULL, NULL);
    if (fail && allocation_number < fail_allocation_number) result = -2;
    fail_allocation_number = 0;
    return result;
}

JNIEXPORT jboolean JNICALL LAB(checkDisplay)(JNIEnv *env, jclass cls, jlong gen,
        jint width, jint height, jint w, jint h) {
    return receiver.generation == (uint64_t)gen && receiver.receiver_initialized &&
        receiver.primary_displays == &displays && displays.count == 1 &&
        displays.values[0] == &primary && receiver.primary_descriptor == &primary &&
        primary.alive && primary.count == 3 && primary.values[0] == &primary_identifier &&
        primary.values[1]->number == width && primary.values[2]->number == height &&
        !ownership_errors && (w ? receiver.secondary_descriptor && live_objects > 0 &&
            receiver.secondary_geometry.logical_width_px == w &&
            receiver.secondary_geometry.logical_height_px == h :
            !receiver.secondary_descriptor && !live_objects);
}

JNIEXPORT jint JNICALL LAB(withdrawDisplay)(JNIEnv *env, jclass cls, jlong gen) {
    return cl_receiver_display_withdraw_secondary(&receiver, &api, gen);
}

JNIEXPORT jboolean JNICALL LAB(endDisplay)(JNIEnv *env, jclass cls, jlong gen) {
    return !cl_receiver_display_end_session(&receiver, &api, gen) &&
        !receiver.primary_descriptor && !receiver.secondary_descriptor &&
        !receiver.receiver_initialized && !live_objects && !ownership_errors;
}

/* Report categories only. Never emit paths or read descriptor contents. */
JNIEXPORT jint JNICALL LAB(fdClass)(JNIEnv *env, jclass cls, jint fd) {
    char path[48], target[256];
    snprintf(path, sizeof(path), "/proc/self/fd/%d", fd);
    ssize_t n = readlink(path, target, sizeof(target) - 1);
    if (n < 0) return -1;
    target[n] = 0;
    if (!strcmp(target, "/dev/urandom")) return 1;
    if (!strcmp(target, "/dev/random")) return 2;
    if (!strncmp(target, "socket:", 7)) return 3;
    if (!strncmp(target, "pipe:", 5)) return 4;
    if (!strncmp(target, "/dev/", 5)) return 5;
    if (!strncmp(target, "/system/", 8)) return 6;
    if (!strncmp(target, "/data/", 6)) return 7;
    if (!strncmp(target, "anon_inode:", 11)) return 8;
    if (!strncmp(target, "/proc/", 6)) return 9;
    return 0;
}
#endif
