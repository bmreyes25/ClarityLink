/* Fixed-fixture Dalvik probe only. Share the ARM harness and its lifetime
 * assertions. No native pointer escapes into Java. */
#include <jni.h>
#define CL_LAB_JNI
#include "arm_info_harness.c"

/* The harness has one static pool. The synchronized Kotlin entry serializes
 * calls and the encoder runs inline, with no asynchronous callbacks. */
typedef struct {
    JNIEnv *env;
    jobject snapshot;
    unsigned callbacks;
} Export;
static Export *active;

static jobject convert(JNIEnv *env, const TestObject *value) {
    if (!value || !value->alive || (*env)->PushLocalFrame(env, 16) < 0) return NULL;
    jobject result = NULL;
    if (value->kind == OBJ_STRING) {
        result = (*env)->NewStringUTF(env, value->string);
    } else if (value->kind == OBJ_NUMBER) {
        jclass cls = (*env)->FindClass(env, "java/lang/Long");
        jmethodID ctor = cls ? (*env)->GetMethodID(env, cls, "<init>", "(J)V") : NULL;
        if (ctor) result = (*env)->NewObject(env, cls, ctor, (jlong)value->number);
    } else if (value->kind == OBJ_ARRAY || value->kind == OBJ_DICTIONARY) {
        int map = value->kind == OBJ_DICTIONARY;
        jclass cls = (*env)->FindClass(env, map ? "java/util/LinkedHashMap" : "java/util/ArrayList");
        jmethodID ctor = cls ? (*env)->GetMethodID(env, cls, "<init>", "()V") : NULL;
        jmethodID insert = ctor ? (*env)->GetMethodID(env, cls, map ? "put" : "add",
            map ? "(Ljava/lang/Object;Ljava/lang/Object;)Ljava/lang/Object;" : "(Ljava/lang/Object;)Z") : NULL;
        if (insert) result = (*env)->NewObject(env, cls, ctor);
        for (unsigned i = 0; result && i < value->count; ++i) {
            jobject child = convert(env, value->values[i]);
            if (!child) { result = NULL; break; }
            if (map) {
                jobject key = convert(env, value->keys[i]);
                if (!key) { result = NULL; break; }
                (*env)->CallObjectMethod(env, result, insert, key, child);
                (*env)->DeleteLocalRef(env, key);
            } else {
                (*env)->CallBooleanMethod(env, result, insert, child);
            }
            (*env)->DeleteLocalRef(env, child);
            if ((*env)->ExceptionCheck(env)) result = NULL;
        }
    }
    return (*env)->PopLocalFrame(env, result);
}

static int export_response(const TestObject *response) {
    ++active->callbacks;
    active->snapshot = convert(active->env, response);
    return active->snapshot != NULL && !reject_export;
}

JNIEXPORT jobject JNICALL Java_org_claritylink_lab_PlayPortApi17ProbeKt_produce(
        JNIEnv *env, jclass cls, jboolean reject, jintArray stats) {
    (void)cls;
    Export call = {env, NULL, 0};
    active = &call;
    reject_export = reject;
    int status = cl_native_lab_producer_test_entry();
    active = NULL;
    reject_export = 0;
    if ((*env)->ExceptionCheck(env)) return NULL;
    if (status || call.callbacks != 1 || live_objects || ownership_errors || !call.snapshot) {
        jclass error = (*env)->FindClass(env, "java/lang/AssertionError");
        if (error) (*env)->ThrowNew(env, error, "ARM producer or ownership invariant failed");
        return NULL;
    }
    jint values[] = {(jint)call.callbacks, live_objects, ownership_errors, (jint)pool_used};
    (*env)->SetIntArrayRegion(env, stats, 0, 4, values);
    return reject ? NULL : call.snapshot;
}
