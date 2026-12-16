package org.claritylink.android.nav;

import java.io.File;
import java.nio.file.Files;
import java.util.ArrayList;
import java.util.Collections;
import java.util.List;

/** Focused host-side regression against independently encoded Annex-B access units. */
public final class H264StartupQueueTest {
    private static int assertions;
    public static void main(String[] args) throws Exception {
        File root = new File(args[0]);
        byte[] config = Files.readAllBytes(new File(root, "codec-config.h264").toPath());
        List<File> files = new ArrayList<File>();
        for (File file : root.listFiles()) if (file.getName().startsWith("frame-")) files.add(file);
        Collections.sort(files);
        List<byte[]> frames = new ArrayList<byte[]>();
        for (File file : files) frames.add(Files.readAllBytes(file.toPath()));
        int idr = -1, predictive = -1;
        for (int i = 0; i < frames.size(); i++) {
            int type = firstVclType(frames.get(i));
            if (type == 5 && idr < 0) idr = i;
            if (type == 1 && predictive < 0) predictive = i;
        }
        check(idr >= 0 && predictive >= 0, "fixture has IDR and P picture");
        NavigationVideoSessionTest.run(config, frames.get(idr), frames.get(predictive));

        H264StartupQueue queue = new H264StartupQueue(config, 1, 2, 1024 * 1024);
        check(queue.offer(frames.get(predictive), 10, 1) == H264StartupQueue.OfferResult.WAITING_FOR_IDR,
                "reject P before sync");
        check(queue.offer(frames.get(idr), 20, 1) == H264StartupQueue.OfferResult.ACCEPTED, "accept clean IDR");
        check(queue.offer(frames.get(predictive), 30, 1) == H264StartupQueue.OfferResult.ACCEPTED,
                "accept P after IDR");
        check(queue.size() == 2 && queue.queuedBytes() <= queue.maxBytes(), "bounded queue accounting");
        check(queue.offer(frames.get(predictive), 40, 1) == H264StartupQueue.OfferResult.GOP_DROPPED_NEED_IDR,
                "overflow drops complete GOP");
        check(queue.size() == 0 && queue.needsIdr(), "overflow returns to unsynchronized state");
        check(queue.offer(frames.get(predictive), 50, 1) == H264StartupQueue.OfferResult.WAITING_FOR_IDR,
                "backpressure requires a fresh IDR");
        check(queue.offer(frames.get(idr), 60, 2) == H264StartupQueue.OfferResult.STALE_GENERATION,
                "reject unexpected future generation");
        check(queue.offer(frames.get(idr), 60, 1) == H264StartupQueue.OfferResult.ACCEPTED,
                "resynchronize at IDR");
        H264StartupQueue.Frame first = queue.poll();
        check(first != null && first.idr && first.presentationTimeUs == 60, "deliver IDR first");
        check(queue.offer(frames.get(predictive), 60, 1) == H264StartupQueue.OfferResult.NON_MONOTONIC_TIMESTAMP,
                "reject repeated timestamp");

        queue.resetForSurface();
        check(queue.size() == 0 && queue.needsIdr(), "surface recreation clears dependent frames");
        check(queue.offer(frames.get(predictive), 70, 1) == H264StartupQueue.OfferResult.WAITING_FOR_IDR,
                "surface recreation waits for IDR");
        queue.beginStream(config, 2);
        check(queue.offer(frames.get(idr), 80, 1) == H264StartupQueue.OfferResult.STALE_GENERATION,
                "disconnect/reconnect fences previous generation");
        check(queue.offer(frames.get(idr), 10, 2) == H264StartupQueue.OfferResult.ACCEPTED,
                "new stream accepts fresh IDR and timestamp epoch");
        queue.close();
        queue.close();
        check(queue.isClosed() && queue.poll() == null &&
                queue.offer(frames.get(idr), 20, 2) == H264StartupQueue.OfferResult.CLOSED,
                "cleanup is complete and idempotent");
        System.out.println("H264StartupQueueTest: " + assertions + " assertions passed");
    }

    private static int firstVclType(byte[] data) {
        for (int i=0; i+4<data.length; i++) {
            int start = data[i]==0 && data[i+1]==0 && data[i+2]==0 && data[i+3]==1 ? 4 :
                    data[i]==0 && data[i+1]==0 && data[i+2]==1 ? 3 : 0;
            if (start > 0 && i+start<data.length) {
                int type=data[i+start]&31;
                if (type==1 || type==5) return type;
            }
        }
        return -1;
    }
    private static void check(boolean result, String label) {
        assertions++;
        if (!result) throw new AssertionError(label);
    }
}
