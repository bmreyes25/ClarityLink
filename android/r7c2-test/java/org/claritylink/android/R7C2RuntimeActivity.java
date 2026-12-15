package org.claritylink.android;

import android.app.Activity;
import android.content.Context;
import android.graphics.Bitmap;
import android.graphics.Color;
import android.hardware.display.DisplayManager;
import android.hardware.usb.UsbManager;
import android.media.AudioFormat;
import android.os.Bundle;
import android.os.Debug;
import android.os.Handler;
import android.os.Looper;
import android.os.SystemClock;
import android.util.Base64;
import android.util.Log;
import android.view.Display;
import android.view.Gravity;
import android.view.Surface;
import android.view.SurfaceHolder;
import android.view.SurfaceView;
import android.widget.FrameLayout;
import java.io.ByteArrayOutputStream;
import java.io.FileOutputStream;
import java.io.InputStream;
import java.net.ServerSocket;
import java.net.Socket;
import java.io.OutputStream;
import java.util.Collections;
import java.util.ArrayList;
import java.util.HashSet;
import java.util.List;
import java.util.Map;
import java.util.Set;
import java.util.concurrent.CountDownLatch;
import java.util.concurrent.TimeUnit;

/** Explicit emulator-only R7C2 instrumentation; all media/auth inputs are synthetic lab data. */
public final class R7C2RuntimeActivity extends Activity {
    private static final String TAG = "ClarityLinkR7C2";
    private final Object surfaceLock = new Object();
    private Surface primarySurface;
    private Surface fallbackSecondarySurface;
    private Surface presentationSurface;
    private SurfaceView fallbackView;
    private PrimaryDisplayHost primaryView;
    private FrameLayout rootView;
    private SecondaryDisplayHost secondaryHost;
    private Display secondaryDisplay;
    private volatile TextureViewVideoOutput integratedTextureOutput;
    private final Object integratedLifecycleLock = new Object();
    private long integratedReceiver;
    private long integratedSecondaryHandle;
    private long integratedSecondaryGeneration;
    private boolean integratedSecondaryRetired;
    private volatile boolean integratedSecondaryCloseResult;
    private volatile CountDownLatch secondarySurfaceCreated;
    private volatile CountDownLatch secondarySurfaceDestroyed;
    private CountDownLatch primarySurfaceDestroyed;
    private volatile CountDownLatch primarySurfaceCreated;
    private volatile long activeRaceReceiver;
    private volatile long activeRacePrimarySurface;
    private volatile long activeRaceSecondarySurface;
    private volatile boolean activeSocketRace;
    private AndroidAudioAdapter activityDestroyAudio;
    private InputBridge activityDestroyInput;
    private final CountDownLatch activityDestroyed = new CountDownLatch(1);
    private final CountDownLatch displayWithdrawal = new CountDownLatch(1);
    private final Handler mainHandler = new Handler(Looper.getMainLooper());
    private volatile CountDownLatch destructionHeartbeat;
    private boolean started;
    private String runtimeFailure;
    private volatile String activeTestCase = "startup";
    private volatile String focusedEvidence = "NONE";
    private volatile String primarySurfaceGeometry = "pending";
    private final long activityGeneration = SystemClock.elapsedRealtimeNanos();

    public void onCreate(Bundle state) {
        super.onCreate(state);
        record("ACTIVITY_CREATED");
        rootView = new FrameLayout(this);
        primaryView = new PrimaryDisplayHost(this);
        PrimaryDisplayHost primary = primaryView;
        primary.getHolder().addCallback(new SurfaceHolder.Callback() {
            public void surfaceCreated(SurfaceHolder holder) { }
            public void surfaceChanged(SurfaceHolder holder, int format, int width, int height) {
                primarySurfaceGeometry = width + "x" + height + " view=" +
                        primaryView.getWidth() + "x" + primaryView.getHeight() + " frame=" +
                        holder.getSurfaceFrame().width() + "x" + holder.getSurfaceFrame().height();
                record("PRIMARY_SURFACE_EXTENT=" + primarySurfaceGeometry);
            }
            public void surfaceDestroyed(SurfaceHolder holder) { }
        });
        primary.setListener(new PrimaryDisplayHost.Listener() {
            public void onSurface(Surface surface) {
                record(surface == null ? "PRIMARY_SURFACE_DESTROYED" : "PRIMARY_SURFACE_CREATED");
                if(surface!=null) record("PRIMARY_SURFACE_READY displayId=0");
                synchronized(surfaceLock) { primarySurface=surface; }
                CountDownLatch created=primarySurfaceCreated;
                if(created!=null) created.countDown();
                maybeStart();
            }
            public void onSurfaceLost() {
                synchronized(surfaceLock) { primarySurface=null; }
                long handle=activeRacePrimarySurface; activeRacePrimarySurface=0;
                if(handle>0) { NativeBridge.nativeReleaseSurface(handle); record("PRIMARY_SURFACE_NATIVE_OWNER_RELEASED"); }
                final CountDownLatch heartbeat=destructionHeartbeat;
                if(heartbeat!=null)mainHandler.post(new Runnable(){public void run(){record("POST_SURFACE_MAIN_LOOPER_HEARTBEAT");heartbeat.countDown();}});
                CountDownLatch destroyed=primarySurfaceDestroyed;
                if(destroyed!=null) destroyed.countDown();
            }
        });
        fallbackView = new SurfaceView(this);
        fallbackView.getHolder().addCallback(new SurfaceHolder.Callback() {
            public void surfaceCreated(SurfaceHolder holder) { record("SECONDARY_SURFACE_CREATED"); synchronized(surfaceLock) { fallbackSecondarySurface=holder.getSurface(); } maybeStart(); }
            public void surfaceChanged(SurfaceHolder holder,int format,int width,int height) { }
            public void surfaceDestroyed(SurfaceHolder holder) { record("SECONDARY_SURFACE_DESTROYED"); synchronized(surfaceLock) { fallbackSecondarySurface=null; } }
        });
        String requestedCase = getIntent().getStringExtra("r7c6Case");
        boolean clarityQualification = "civic-qualification-media".equals(requestedCase) ||
                "civic-primary-only-media".equals(requestedCase);
        if (clarityQualification && getActionBar() != null) getActionBar().hide();
        int primaryHostWidth = clarityQualification ? 800 : 640;
        int primaryHostHeight = 480;
        FrameLayout.LayoutParams p = new FrameLayout.LayoutParams(primaryHostWidth,primaryHostHeight,
                Gravity.TOP|Gravity.LEFT);
        rootView.addView(primary,p);
        FrameLayout.LayoutParams f = new FrameLayout.LayoutParams(240,180,Gravity.BOTTOM|Gravity.RIGHT);
        rootView.addView(fallbackView,f);
        setContentView(rootView);
        if (clarityQualification) record("PRIMARY_HOST_REQUESTED=" + primaryHostWidth + "x" + primaryHostHeight);
        record("PROCESS_READY api="+android.os.Build.VERSION.SDK_INT+" runtime="+System.getProperty("java.vm.name"));
        enumerateDisplays();
    }

    private void runDeterministicRaceSuite(final Surface primary, final byte[] h110,
                                           final byte[] h111) throws Exception {
        assertRaceIdle("suite-start");
        runSetupCancellationRace(primary, h110, false);
        assertRaceIdle("after-setup-primary");
        runSetupCancellationRace(primary, h110, true);
        assertRaceIdle("after-setup-secondary");
        runDecodeCancellationRace(primary, h110, h111, 110);
        assertRaceIdle("after-decode-primary");
        for(int i=0;i<25;i++) {
            runDecodeCancellationRace(primary,h110,h111,111);
            assertRaceIdle("after-type111-decode-cancel-"+i);
        }
        runFrameworkPrimarySurfaceDestroyRace(primary, h110);
        assertRaceIdle("after-primary-surface");
        runFrameworkSecondarySurfaceDestroyRace(primary, h110, h111, false);
        assertRaceIdle("after-type111-surface-1");
        for(int i=1;i<25;i++) { runFrameworkSecondarySurfaceDestroyRace(primary,h110,h111,false); assertRaceIdle("after-type111-surface-"+i); }
        for(int i=0;i<25;i++) { runType111PeerCloseIsolation(primary,h110); assertRaceIdle("after-peer-close-"+i); }
        runFrameworkSecondarySurfaceDestroyRace(primary, h110, h111, true);
        assertRaceIdle("after-presentation-dismiss-1");
        for(int i=1;i<25;i++) {
            recreateSecondaryPresentation();
            runFrameworkSecondarySurfaceDestroyRace(primary,h110,h111,true);
            assertRaceIdle("after-presentation-dismiss-"+i);
        }
        runNativeSocketReadShutdownRace();
        assertRaceIdle("after-socket-read-shutdown");
        runNativeSocketWriteShutdownRace();
        assertRaceIdle("after-socket-write-shutdown");
        runActivityDestroyDuringDualStream(primary,h110,h111);
        assertRaceIdle("after-activity-destroy");
        record("R7C6_DETERMINISTIC_RACE_SUITE=PASS type111_surface=25 presentation=25 peer_close=25");
    }

    private void recreateSecondaryPresentation() throws Exception {
        if(secondaryDisplay==null || !secondaryDisplay.isValid())
            throw new IllegalStateException("synthetic secondary Display unavailable for Presentation recreation");
        secondarySurfaceCreated=new CountDownLatch(1);
        runOnUiThread(new Runnable(){public void run(){
            secondaryHost=new SecondaryDisplayHost(new SecondaryDisplayHost.Listener(){
                public void state(DisplayPolicy.Admission state){record("PRESENTATION_STATE="+state.name());}
                public void surface(Surface surface){
                    synchronized(surfaceLock){presentationSurface=surface;}
                    if(surface==null){
                        record("SECONDARY_SURFACE_DESTROYED");
                        long handle=activeRaceSecondarySurface;activeRaceSecondarySurface=0;
                        if(handle>0){NativeBridge.nativeReleaseSurface(handle);record("SECONDARY_SINK_INVALIDATED");}
                        CountDownLatch destroyed=secondarySurfaceDestroyed;
                        if(destroyed!=null)destroyed.countDown();
                    }else{
                        CountDownLatch created=secondarySurfaceCreated;
                        if(created!=null)created.countDown();
                    }
                    maybeStart();
                }
                public void error(String operation,String type){record("PRESENTATION_ERROR="+operation+":"+type);}
            });
            if(!secondaryHost.showOfflineLabForRuntimeTest(R7C2RuntimeActivity.this,secondaryDisplay,
                    1001,DisplayPolicy.FULL_FRAME_TEST_LAYOUT))
                record("PRESENTATION_RECREATE_REJECTED");
        }});
        if(!secondarySurfaceCreated.await(5,TimeUnit.SECONDS)||presentationSurface==null)
            throw new IllegalStateException("secondary Presentation Surface recreation timed out");
    }

    private void runType111PeerCloseIsolation(final Surface primary,final byte[] h110)throws Exception{
        final long generation=40500;
        final Surface secondary=presentationSurface!=null?presentationSurface:fallbackSecondarySurface;
        final long p=NativeBridge.nativeAttachSurface(primary,generation,110,generation*2);
        final long s=NativeBridge.nativeAttachSurface(secondary,generation,111,generation*2+1);
        final long receiver=NativeBridge.nativeCreateReceiver(generation,p,s,true);
        if(!NativeBridge.nativeSetup(receiver,generation,1100,1101,true))
            throw new IllegalStateException("Type111 peer-close SETUP failed");
        final ServerSocket server=new ServerSocket(0,1,java.net.InetAddress.getByName("127.0.0.1"));
        final CountDownLatch accepted=new CountDownLatch(1);
        Thread peer=new Thread(new Runnable(){public void run(){
            try{Socket socket=server.accept();accepted.countDown();socket.close();}
            catch(Throwable t){record("TYPE111_PEER_CLOSE_PEER_ERROR="+t.getClass().getSimpleName());}
        }},"r7c6-type111-peer-close");
        peer.start();
        final boolean[] delivered={true};
        Thread read=new Thread(new Runnable(){public void run(){
            delivered[0]=R7C3TestBridge.receiveSocketFrame(receiver,generation,"127.0.0.1",
                    server.getLocalPort(),3000,111);
        }},"r7c6-type111-peer-reader");
        read.start();
        if(!accepted.await(5,TimeUnit.SECONDS))throw new IllegalStateException("Type111 peer was not accepted");
        read.join(5000);peer.join(5000);server.close();
        long[] counts=NativeBridge.nativeDebugResourceCounts();
        if(read.isAlive()||peer.isAlive()||delivered[0]||counts[4]!=1||counts[5]!=1||
                !NativeBridge.nativeTestIngestSyntheticPacket(receiver,generation,packet(generation,110,1100,h110)))
            throw new IllegalStateException("Type111 peer close did not isolate and preserve Type110");
        NativeBridge.nativeDisconnect(receiver);NativeBridge.nativeReleaseReceiver(receiver);
        NativeBridge.nativeReleaseSurface(p);NativeBridge.nativeReleaseSurface(s);
        requireNativeZero("Type111 peer close cleanup");
        record("TYPE111_PEER_CLOSE_ISOLATION=PASS");
    }

    private void runActivityDestroyDuringDualStream(final Surface primary,final byte[] h110,final byte[] h111)throws Exception{
        final long generation=40610;
        final Surface secondary=presentationSurface!=null?presentationSurface:fallbackSecondarySurface;
        final long p=NativeBridge.nativeAttachSurface(primary,generation,110,generation*2);
        final long s=NativeBridge.nativeAttachSurface(secondary,generation,111,generation*2+1);
        final long receiver=NativeBridge.nativeCreateReceiver(generation,p,s,true);
        if(!NativeBridge.nativeSetup(receiver,generation,1100,1101,true))
            throw new IllegalStateException("Activity-destroy SETUP failed");
        assertRaceIdle("activity-destroy-before");
        if(!NativeBridge.nativeTestIngestSyntheticPacket(receiver,generation,packet(generation,110,1100,h110)) ||
                !NativeBridge.nativeTestIngestSyntheticPacket(receiver,generation,packet(generation,111,1101,h111)))
            throw new IllegalStateException("Activity-destroy dual-stream decode/post did not become active");
        activeRaceReceiver=receiver;activeRacePrimarySurface=p;activeRaceSecondarySurface=s;
        activityDestroyAudio=new AndroidAudioAdapter(this);
        if(!activityDestroyAudio.open(44100,2,AudioFormat.ENCODING_PCM_16BIT))
            throw new IllegalStateException("Activity-destroy AudioTrack could not open");
        activityDestroyInput=new InputBridge(Collections.<String>emptySet());
        final ServerSocket primaryServer=new ServerSocket(0,1,java.net.InetAddress.getByName("127.0.0.1"));
        final ServerSocket secondaryServer=new ServerSocket(0,1,java.net.InetAddress.getByName("127.0.0.1"));
        final CountDownLatch accepted=new CountDownLatch(2);
        Thread primaryPeer=waitForSocketClose(primaryServer,accepted,"r7c7-activity-primary-peer");
        Thread secondaryPeer=waitForSocketClose(secondaryServer,accepted,"r7c7-activity-secondary-peer");
        primaryPeer.start(); secondaryPeer.start();
        if(!R7C6TestBridge.armCheckpoint(R7C6TestBridge.SOCKET_READ_ACTIVE,generation,111,5000))
            throw new IllegalStateException("Activity-destroy socket checkpoint arm failed");
        final boolean[] delivered={true,true};
        Thread primaryRead=new Thread(new Runnable(){public void run(){
            delivered[0]=R7C3TestBridge.receiveSocketFrame(receiver,generation,"127.0.0.1",
                    primaryServer.getLocalPort(),5000,110);
        }},"r7c7-activity-primary-reader");
        Thread secondaryRead=new Thread(new Runnable(){public void run(){
            delivered[1]=R7C3TestBridge.receiveSocketFrame(receiver,generation,"127.0.0.1",
                    secondaryServer.getLocalPort(),5000,111);
        }},"r7c7-activity-secondary-reader");
        activeSocketRace=true; primaryRead.start(); secondaryRead.start();
        if(!accepted.await(5,TimeUnit.SECONDS)||!R7C6TestBridge.waitForCheckpoint(
                R7C6TestBridge.SOCKET_READ_ACTIVE,generation,111,5000))
            throw new IllegalStateException("Activity-destroy read checkpoint missing");
        if(!R7C6TestBridge.resetForNextCase(5000))
            throw new IllegalStateException("Activity-destroy checkpoint waiter did not leave before finish");
        assertRaceIdle("activity-destroy-before-finish");
        final CountDownLatch heartbeat = new CountDownLatch(1);
        final CountDownLatch postSurfaceHeartbeat = new CountDownLatch(1);
        destructionHeartbeat=postSurfaceHeartbeat;
        runOnUiThread(new Runnable(){public void run(){
            record("ACTIVITY_DESTROY_REQUESTED");
            mainHandler.post(new Runnable(){public void run(){record("MAIN_LOOPER_HEARTBEAT");heartbeat.countDown();}});
            if(secondaryHost!=null)secondaryHost.close();
            finish();
        }});
        boolean heartbeatResponsive=heartbeat.await(5,TimeUnit.SECONDS);
        record("MAIN_LOOPER_HEARTBEAT_RESULT="+(heartbeatResponsive?"RESPONSIVE":"BLOCKED_OR_LIFECYCLE_OCCUPIED"));
        if(!activityDestroyed.await(15000,TimeUnit.MILLISECONDS)) {
            dumpFailureState("onDestroy timeout");
            throw new IllegalStateException("framework onDestroy callback missing");
        }
        boolean afterSurfaceResponsive=postSurfaceHeartbeat.await(5,TimeUnit.SECONDS);
        record("POST_SURFACE_MAIN_LOOPER_HEARTBEAT_RESULT="+(afterSurfaceResponsive?"RESPONSIVE":"LIFECYCLE_TRANSITION_OCCUPIED"));
        destructionHeartbeat=null;
        primaryRead.join(5000); secondaryRead.join(5000); primaryPeer.join(5000); secondaryPeer.join(5000);
        primaryServer.close(); secondaryServer.close(); activeSocketRace=false;
        if(primaryRead.isAlive()||secondaryRead.isAlive()||primaryPeer.isAlive()||secondaryPeer.isAlive()||
                delivered[0]||delivered[1]||activityDestroyAudio!=null||activityDestroyInput!=null)
            throw new IllegalStateException("Activity destruction did not release owned runtime adapters");
        requireNativeZero("Activity destroy race cleanup");
        assertRaceIdle("activity-destroy-after");
        record("ACTIVITY_DESTROY_DUAL_STREAM_RACE=PASS repeat="+getIntent().getIntExtra("r7c7Repeat",1));
    }

    private Thread waitForSocketClose(final ServerSocket server,final CountDownLatch accepted,final String name) {
        return new Thread(new Runnable(){public void run(){
            try{Socket socket=server.accept();accepted.countDown();while(socket.getInputStream().read()>=0){}socket.close();}
            catch(Throwable t){record("ACTIVITY_DESTROY_PEER_ERROR name="+name+" type="+t.getClass().getSimpleName());}
        }},name);
    }

    private void assertRaceIdle(String phase) {
        boolean idle=R7C6TestBridge.raceControllerIdle();
        record("RACE_CONTROLLER_STATE phase="+phase+" idle="+idle);
        if(!idle)throw new IllegalStateException("race controller not idle at "+phase);
    }

    private void dumpFailureState(String reason) {
        record("ACTIVITY_DESTROY_FAILURE="+reason+" native="+java.util.Arrays.toString(NativeBridge.nativeDebugResourceCounts())+
                " sockets="+R7C3TestBridge.openSocketDescriptorCount()+" raceIdle="+R7C6TestBridge.raceControllerIdle());
        Thread[] threads=new Thread[Thread.activeCount()*2+8];
        int count=Thread.enumerate(threads);
        for(int i=0;i<count;i++)if(threads[i]!=null){
            record("THREAD name="+threads[i].getName()+" state="+threads[i].getState()+
                    " daemon="+threads[i].isDaemon()+" id="+threads[i].getId());
            StackTraceElement[] stack=threads[i].getStackTrace();
            for(int frame=0;frame<Math.min(stack.length,12);frame++)record("THREAD_FRAME name="+
                    threads[i].getName()+" frame="+stack[frame].toString());
        }
    }

    private void runFrameworkPrimarySurfaceDestroyRace(final Surface primary, final byte[] h110)
            throws Exception {
        final Surface secondary = presentationSurface != null ? presentationSurface : fallbackSecondarySurface;
        if (primary == null || secondary == null) throw new IllegalStateException("primary race surfaces unavailable");
        final long generation=40410;
        final long p=NativeBridge.nativeAttachSurface(primary,generation,110,generation*2);
        final long s=NativeBridge.nativeAttachSurface(secondary,generation,111,generation*2+1);
        final long receiver=NativeBridge.nativeCreateReceiver(generation,p,s,true);
        if(!NativeBridge.nativeSetup(receiver,generation,1100,1101,true))
            throw new IllegalStateException("primary Surface race SETUP failed");
        activeRaceReceiver=receiver; activeRacePrimarySurface=p; activeRaceSecondarySurface=s;
        primarySurfaceDestroyed=new CountDownLatch(1);
        final int checkpoint=R7C6TestBridge.DECODE_PRIMARY_BEFORE_POST;
        if(!R7C6TestBridge.armCheckpoint(checkpoint,generation,110,5000))
            throw new IllegalStateException("could not arm primary Surface checkpoint");
        final boolean[] result={true}; final Throwable[] failure={null};
        Thread decode=new Thread(new Runnable(){public void run(){
            try { result[0]=NativeBridge.nativeTestIngestSyntheticPacket(receiver,generation,
                    packet(generation,110,1100,h110)); }
            catch(Throwable t){failure[0]=t;}
        }},"r7c6-primary-surface-race");
        decode.start();
        if(!R7C6TestBridge.waitForCheckpoint(checkpoint,generation,110,5000))
            throw new IllegalStateException("primary decoded frame did not reach pre-post checkpoint");
        runOnUiThread(new Runnable(){public void run(){rootView.removeView(primaryView);}});
        if(!primarySurfaceDestroyed.await(5,TimeUnit.SECONDS))
            throw new IllegalStateException("primary framework surfaceDestroyed callback missing");
        if(!R7C6TestBridge.releaseCheckpoint(checkpoint,generation,110))
            throw new IllegalStateException("primary Surface checkpoint release failed");
        decode.join(5000);
        if(decode.isAlive() || failure[0]!=null || result[0])
            throw new IllegalStateException("Type110 posted after framework Surface destruction");
        long[] counts=NativeBridge.nativeDebugResourceCounts();
        if(counts[4]!=0 || counts[5]!=0 || counts[1]!=1)
            throw new IllegalStateException("Type110 Surface loss did not close both streams and release primary owner");
        NativeBridge.nativeReleaseReceiver(receiver);
        NativeBridge.nativeReleaseSurface(s);
        activeRaceReceiver=0; activeRaceSecondarySurface=0;
        requireNativeZero("primary framework Surface race cleanup");
        R7C6TestBridge.clearCheckpoints();
        record("TYPE110_SURFACE_DESTROY_FRAME_RACE=PASS_SESSION_CLOSED");
        primarySurfaceCreated=new CountDownLatch(1);
        runOnUiThread(new Runnable(){public void run(){
            rootView.addView(primaryView,new FrameLayout.LayoutParams(640,480,Gravity.TOP|Gravity.LEFT));
        }});
        if(!primarySurfaceCreated.await(5,TimeUnit.SECONDS) || primarySurface==null)
            throw new IllegalStateException("primary Surface recreation failed after race");
    }

    private void runFrameworkSecondarySurfaceDestroyRace(final Surface primary, final byte[] h110,
                                                           final byte[] h111, final boolean dismiss)
            throws Exception {
        if (presentationSurface == null || secondaryHost == null)
            throw new IllegalStateException("framework secondary Surface/Presentation unavailable");
        final long generation = dismiss ? 40222 : 40221;
        final long p = NativeBridge.nativeAttachSurface(primary, generation, 110, generation * 2);
        final long s = NativeBridge.nativeAttachSurface(presentationSurface, generation, 111, generation * 2 + 1);
        final long receiver = NativeBridge.nativeCreateReceiver(generation, p, s, true);
        if (!NativeBridge.nativeSetup(receiver, generation, 1100, 1101, true))
            throw new IllegalStateException("framework Surface race SETUP failed");
        activeRaceReceiver = receiver;
        activeRacePrimarySurface = p;
        activeRaceSecondarySurface = s;
        secondarySurfaceDestroyed = new CountDownLatch(1);
        final int checkpoint = R7C6TestBridge.DECODE_SECONDARY_BEFORE_POST;
        if (!R7C6TestBridge.armCheckpoint(checkpoint, generation, 111, 5000))
            throw new IllegalStateException("could not arm framework Surface checkpoint");
        final boolean[] result = {true};
        final Throwable[] failure = {null};
        Thread decode = new Thread(new Runnable() { public void run() {
            try { result[0] = NativeBridge.nativeTestIngestSyntheticPacket(receiver, generation,
                    packet(generation, 111, 1101, h111)); }
            catch (Throwable t) { failure[0] = t; }
        }}, "r7c6-framework-surface-race");
        decode.start();
        if (!R7C6TestBridge.waitForCheckpoint(checkpoint, generation, 111, 5000))
            throw new IllegalStateException("decoded Type111 frame did not reach pre-post checkpoint");
        runOnUiThread(new Runnable() { public void run() {
            if (dismiss) secondaryHost.close();
            else if (!secondaryHost.destroySurfaceForRuntimeTest())
                record("FRAMEWORK_SURFACE_DESTROY_REQUEST_REJECTED");
        }});
        if (!secondarySurfaceDestroyed.await(20, TimeUnit.SECONDS))
            throw new IllegalStateException("framework surfaceDestroyed callback missing dismiss=" + dismiss);
        if (!R7C6TestBridge.releaseCheckpoint(checkpoint, generation, 111))
            throw new IllegalStateException("framework Surface checkpoint release failed");
        decode.join(5000);
        if (decode.isAlive() || failure[0] != null || result[0])
            throw new IllegalStateException("Type111 frame posted after framework Surface loss");
        if (activeRaceSecondarySurface != 0)
            throw new IllegalStateException("secondary Surface callback retained a native sink owner");
        long[] counts = NativeBridge.nativeDebugResourceCounts();
        if (counts[4] != 1 || counts[5] != 1)
            throw new IllegalStateException("Type111 framework Surface loss did not preserve only Type110");
        if (!NativeBridge.nativeTestIngestSyntheticPacket(receiver, generation,
                packet(generation, 110, 1100, h110)))
            throw new IllegalStateException("Type110 could not post after Type111 framework Surface loss");
        NativeBridge.nativeDisconnect(receiver);
        NativeBridge.nativeReleaseReceiver(receiver);
        NativeBridge.nativeReleaseSurface(p);
        activeRaceReceiver = 0;
        activeRacePrimarySurface = 0;
        requireNativeZero("framework Surface race cleanup");
        R7C6TestBridge.clearCheckpoints();
        record(dismiss ? "PRESENTATION_DISMISS_FRAME_RACE=PASS_TYPE110_RETAINED" :
                "TYPE111_SURFACE_DESTROY_FRAME_RACE=PASS_TYPE110_RETAINED");
        if (!dismiss) {
            secondarySurfaceCreated = new CountDownLatch(1);
            runOnUiThread(new Runnable() { public void run() {
                if (!secondaryHost.recreateSurfaceForRuntimeTest())
                    record("FRAMEWORK_SURFACE_RECREATE_REQUEST_REJECTED");
            }});
            if (!secondarySurfaceCreated.await(20, TimeUnit.SECONDS) || presentationSurface == null)
                throw new IllegalStateException("framework secondary Surface recreation failed");
        }
    }

    private void runSetupCancellationRace(Surface primary, byte[] h264, final boolean secondary)
            throws Exception {
        final long generation = secondary ? 40112 : 40110;
        long p = NativeBridge.nativeAttachSurface(primary, generation, 110, generation * 2);
        long s = NativeBridge.nativeAttachSurface(presentationSurface != null ? presentationSurface : fallbackSecondarySurface,
                generation, 111, generation * 2 + 1);
        final long receiver = NativeBridge.nativeCreateReceiver(generation, p, s, true);
        if (secondary && !R7C6TestBridge.setupStream(receiver, generation, 110, 1100))
            throw new IllegalStateException("primary prerequisite for Type111 setup race failed");
        final int stream = secondary ? 111 : 110;
        final int checkpoint = secondary ? R7C6TestBridge.SETUP_SECONDARY_ALLOCATED :
                R7C6TestBridge.SETUP_PRIMARY_ALLOCATED;
        if (!R7C6TestBridge.armCheckpoint(checkpoint, generation, stream, 5000))
            throw new IllegalStateException("could not arm setup checkpoint");
        final boolean[] result = {true};
        final Throwable[] failure = {null};
        Thread setup = new Thread(new Runnable() { public void run() {
            try { result[0] = R7C6TestBridge.setupStream(receiver, generation, stream,
                    secondary ? 1101 : 1100); }
            catch (Throwable t) { failure[0] = t; }
        }}, "r7c6-setup-race-" + stream);
        setup.start();
        if (!R7C6TestBridge.waitForCheckpoint(checkpoint, generation, stream, 5000))
            throw new IllegalStateException("setup checkpoint was not reached stream=" + stream);
        R7C6TestBridge.requestReceiverClose(receiver, secondary ? 111 : 0);
        if (!R7C6TestBridge.releaseCheckpoint(checkpoint, generation, stream))
            throw new IllegalStateException("setup checkpoint release failed");
        setup.join(5000);
        if (setup.isAlive() || failure[0] != null || result[0])
            throw new IllegalStateException("setup cancellation did not roll back stream=" + stream);
        long[] counts = NativeBridge.nativeDebugResourceCounts();
        if (secondary && (counts[4] != 1 || counts[5] != 1))
            throw new IllegalStateException("Type111 setup rollback did not preserve Type110");
        if (!secondary && (counts[4] != 0 || counts[5] != 0))
            throw new IllegalStateException("Type110 setup rollback retained a stream");
        if (!secondary) NativeBridge.nativeDisconnect(receiver);
        NativeBridge.nativeReleaseReceiver(receiver);
        NativeBridge.nativeReleaseSurface(p);
        NativeBridge.nativeReleaseSurface(s);
        requireNativeZero("setup race cleanup");
        R7C6TestBridge.clearCheckpoints();
        record("SETUP_CANCEL_RACE stream=" + stream + " rollback=PASS");
    }

    private void runDecodeCancellationRace(Surface primary, byte[] h110, byte[] h111,
                                           final int stream) throws Exception {
        final long generation = 40200 + stream;
        long p = NativeBridge.nativeAttachSurface(primary, generation, 110, generation * 2);
        long s = NativeBridge.nativeAttachSurface(presentationSurface != null ? presentationSurface : fallbackSecondarySurface,
                generation, 111, generation * 2 + 1);
        final long receiver = NativeBridge.nativeCreateReceiver(generation, p, s, true);
        if (!NativeBridge.nativeSetup(receiver, generation, 1100, 1101, true))
            throw new IllegalStateException("decode race SETUP failed");
        final int checkpoint = stream == 110 ? R7C6TestBridge.DECODE_PRIMARY_BEFORE_POST :
                R7C6TestBridge.DECODE_SECONDARY_BEFORE_POST;
        final int connection = stream == 110 ? 1100 : 1101;
        final byte[] media = stream == 110 ? h110 : h111;
        final byte[] framed = packet(generation, stream, connection, media);
        if (!R7C6TestBridge.armCheckpoint(checkpoint, generation, stream, 5000))
            throw new IllegalStateException("could not arm decode checkpoint");
        final boolean[] result = {true};
        final Throwable[] failure = {null};
        Thread decode = new Thread(new Runnable() { public void run() {
            try { result[0] = NativeBridge.nativeTestIngestSyntheticPacket(receiver, generation, framed); }
            catch (Throwable t) { failure[0] = t; }
        }}, "r7c6-decode-race-" + stream);
        decode.start();
        if (!R7C6TestBridge.waitForCheckpoint(checkpoint, generation, stream, 5000))
            throw new IllegalStateException("decode checkpoint was not reached stream=" + stream);
        R7C6TestBridge.requestReceiverClose(receiver, stream == 110 ? 0 : 111);
        if (!R7C6TestBridge.releaseCheckpoint(checkpoint, generation, stream))
            throw new IllegalStateException("decode checkpoint release failed");
        decode.join(5000);
        if (decode.isAlive() || failure[0] != null || result[0])
            throw new IllegalStateException("decode cancellation failed stream=" + stream);
        long[] counts = NativeBridge.nativeDebugResourceCounts();
        if (stream == 111) {
            if (counts[4] != 1 || counts[5] != 1)
                throw new IllegalStateException("Type111 decode cancellation did not preserve Type110");
            byte[] primaryFrame = packet(generation, 110, 1100, h110);
            if (!NativeBridge.nativeTestIngestSyntheticPacket(receiver, generation, primaryFrame))
                throw new IllegalStateException("Type110 failed after Type111 decode cancellation");
        } else if (counts[4] != 0 || counts[5] != 0) {
            throw new IllegalStateException("Type110 decode cancellation did not close both streams");
        }
        NativeBridge.nativeDisconnect(receiver);
        NativeBridge.nativeReleaseReceiver(receiver);
        NativeBridge.nativeReleaseSurface(p);
        NativeBridge.nativeReleaseSurface(s);
        requireNativeZero("decode race cleanup");
        R7C6TestBridge.clearCheckpoints();
        record("DECODE_CANCEL_RACE stream=" + stream + " cleanup=PASS");
    }

    private void runNativeSocketReadShutdownRace() throws Exception {
        final long generation = 40310;
        long p = NativeBridge.nativeAttachSurface(primarySurface, generation, 110, 403100);
        long s = NativeBridge.nativeAttachSurface(presentationSurface != null ? presentationSurface : fallbackSecondarySurface,
                generation, 111, 403101);
        final long receiver = NativeBridge.nativeCreateReceiver(generation, p, s, true);
        if (!NativeBridge.nativeSetup(receiver, generation, 1100, 1101, true))
            throw new IllegalStateException("socket read race SETUP failed");
        final ServerSocket server = new ServerSocket(0, 1, java.net.InetAddress.getByName("127.0.0.1"));
        final CountDownLatch accepted = new CountDownLatch(1);
        final Throwable[] peerFailure = {null};
        Thread peer = new Thread(new Runnable() { public void run() {
            try { Socket socket = server.accept(); accepted.countDown();
                while (socket.getInputStream().read() >= 0) { }
                socket.close();
            } catch (Throwable t) { peerFailure[0] = t; }
        }}, "r7c6-read-peer");
        peer.start();
        if (!R7C6TestBridge.armCheckpoint(R7C6TestBridge.SOCKET_READ_ACTIVE, generation, 111, 5000))
            throw new IllegalStateException("could not arm socket read checkpoint");
        final boolean[] result = {true};
        Thread reader = new Thread(new Runnable() { public void run() {
            try { result[0] = R7C3TestBridge.receiveSocketFrame(receiver, generation, "127.0.0.1",
                    server.getLocalPort(), 5000, 111); }
            catch (Throwable t) { peerFailure[0] = t; }
        }}, "r7c6-native-reader");
        reader.start();
        record("SOCKET_READ_PROBE_STARTED");
        if (!accepted.await(5, TimeUnit.SECONDS) || !R7C6TestBridge.waitForCheckpoint(
                R7C6TestBridge.SOCKET_READ_ACTIVE, generation, 111, 5000))
            throw new IllegalStateException("native adapter did not reach active read");
        record("SOCKET_READ_CHECKPOINT_REACHED");
        R7C6TestBridge.shutdownActiveSocket();
        record("SOCKET_READ_SHUTDOWN_REQUESTED");
        R7C6TestBridge.releaseCheckpoint(R7C6TestBridge.SOCKET_READ_ACTIVE, generation, 111);
        reader.join(5000); server.close(); peer.join(5000);
        if (reader.isAlive() || peer.isAlive() || result[0] || peerFailure[0] != null)
            throw new IllegalStateException("native socket read shutdown did not terminate cleanly");
        record("SOCKET_READ_THREADS_JOINED");
        NativeBridge.nativeReleaseReceiver(receiver);
        NativeBridge.nativeReleaseSurface(p); NativeBridge.nativeReleaseSurface(s);
        requireNativeZero("socket read race cleanup");
        R7C6TestBridge.clearCheckpoints();
        record("NATIVE_SOCKET_READ_SHUTDOWN_RACE=PASS");
    }

    private void runNativeSocketWriteShutdownRace() throws Exception {
        final long generation = 40311;
        final ServerSocket server = new ServerSocket(0, 1, java.net.InetAddress.getByName("127.0.0.1"));
        final CountDownLatch accepted = new CountDownLatch(1);
        final Throwable[] peerFailure = {null};
        Thread peer = new Thread(new Runnable() { public void run() {
            try { Socket socket = server.accept(); accepted.countDown();
                while (socket.getInputStream().read() >= 0) { }
                socket.close();
            } catch (Throwable t) { peerFailure[0] = t; }
        }}, "r7c6-write-peer");
        peer.start();
        if (!R7C6TestBridge.armCheckpoint(R7C6TestBridge.SOCKET_WRITE_ACTIVE, generation, 111, 5000))
            throw new IllegalStateException("could not arm socket write checkpoint");
        final int[] result = {1};
        final byte[] data = new byte[65536];
        Thread writer = new Thread(new Runnable() { public void run() {
            result[0] = R7C6TestBridge.connectAndWrite("127.0.0.1", server.getLocalPort(),
                    generation, 111, data, 5000);
        }}, "r7c6-native-writer");
        writer.start();
        if (!accepted.await(5, TimeUnit.SECONDS) || !R7C6TestBridge.waitForCheckpoint(
                R7C6TestBridge.SOCKET_WRITE_ACTIVE, generation, 111, 5000))
            throw new IllegalStateException("native adapter did not reach active write");
        R7C6TestBridge.shutdownActiveSocket();
        R7C6TestBridge.releaseCheckpoint(R7C6TestBridge.SOCKET_WRITE_ACTIVE, generation, 111);
        writer.join(5000); server.close(); peer.join(5000);
        if (writer.isAlive() || peer.isAlive() || result[0] >= 0 || peerFailure[0] != null)
            throw new IllegalStateException("native socket write shutdown did not terminate cleanly");
        R7C6TestBridge.clearCheckpoints();
        record("NATIVE_SOCKET_WRITE_SHUTDOWN_RACE=PASS");
    }

    private void enumerateDisplays() {
        try {
            List<DisplayDiscovery.Info> displays=new DisplayDiscovery(this).enumerate();
            StringBuilder line=new StringBuilder("DISPLAY_COUNT=").append(displays.size());
            for(DisplayDiscovery.Info d:displays) line.append(" id=").append(d.id).append(':').append(d.width).append('x').append(d.height).append('/').append(d.valid);
            record(line.toString());
            DisplayManager manager=(DisplayManager)getSystemService(Context.DISPLAY_SERVICE);
            Display secondary=null;
            for(Display d:manager.getDisplays()) if(d!=null && d.isValid() && d.getDisplayId()!=0) { if(secondary!=null) { secondary=null; break; } secondary=d; }
            if(secondary!=null) {
                secondaryDisplay=secondary;
                final int targetDisplayId=secondary.getDisplayId();
                record("SECONDARY_DISPLAY_ENUMERATED id="+targetDisplayId);
                if (isIntegratedMediaCodecCase()) {
                    showIntegratedTexturePresentation(secondary, targetDisplayId);
                    return;
                }
                secondaryHost=new SecondaryDisplayHost(new SecondaryDisplayHost.Listener() {
                    public void state(DisplayPolicy.Admission state) { record("PRESENTATION_STATE="+state.name()); }
                    public void surface(Surface surface) {
                        synchronized(surfaceLock) { presentationSurface=surface; }
                        if(surface==null) {
                            record("SECONDARY_SURFACE_DESTROYED");
                            displayWithdrawal.countDown();
                            long handle=activeRaceSecondarySurface; activeRaceSecondarySurface=0;
                            if(handle>0) { NativeBridge.nativeReleaseSurface(handle); record("SECONDARY_SINK_INVALIDATED"); }
                            CountDownLatch destroyed=secondarySurfaceDestroyed;
                            if(destroyed!=null) destroyed.countDown();
                        } else {
                            record("SECONDARY_SURFACE_READY displayId="+targetDisplayId);
                            CountDownLatch created=secondarySurfaceCreated;
                            if(created!=null) created.countDown();
                        }
                        maybeStart();
                    }
                    public void error(String op,String type) { record("PRESENTATION_ERROR="+op+":"+type); }
                });
                boolean shown=secondaryHost.showOfflineLabForRuntimeTest(this,secondary,1001,
                        DisplayPolicy.FULL_FRAME_TEST_LAYOUT);
                record("PRESENTATION_LAB_SHOWN="+shown+" displayId="+secondary.getDisplayId());
            } else record("SECONDARY_DISPLAY=ABSENT_OR_AMBIGUOUS");
        } catch(RuntimeException e) { runtimeFailure="display:"+e.getClass().getName(); record("DISPLAY_EXCEPTION="+e.getClass().getName()); }
    }

    /** In the focused integrated case, host Type111 in a fresh TextureView. */
    private void showIntegratedTexturePresentation(Display display, final int displayId) {
        final IntegratedTexturePresentationListener content = new IntegratedTexturePresentationListener(displayId);
        secondaryHost = new SecondaryDisplayHost(content);
        content.host = secondaryHost;
        boolean shown = secondaryHost.showOfflineLabForRuntimeTest(this, display, 1001,
                DisplayPolicy.FULL_FRAME_TEST_LAYOUT);
        record("TEXTURE_PRESENTATION_LAB_SHOWN=" + shown + " displayId=" + displayId);
    }

    private final class IntegratedTexturePresentationListener
            implements SecondaryDisplayHost.HostedContentListener,
                       TextureViewVideoOutput.Listener {
        private final int displayId;
        private final long outputGeneration = 1001;
        private SecondaryDisplayHost host;
        IntegratedTexturePresentationListener(int id) { displayId = id; }
        public void presentationRoot(FrameLayout root) {
            TextureViewVideoOutput output = new TextureViewVideoOutput(root.getContext(), this);
            integratedTextureOutput = output;
            root.addView(output, new FrameLayout.LayoutParams(
                    FrameLayout.LayoutParams.MATCH_PARENT, FrameLayout.LayoutParams.MATCH_PARENT));
            if (!output.activate(outputGeneration))
                record("TEXTURE_OUTPUT_ACTIVATION_FAILED displayId=" + displayId);
        }
        public void onSurfaceChanged(long generation, Surface surface, int width, int height) {
            boolean accepted = host != null && host.hostedSurfaceChanged(generation, surface);
            if (!accepted) record("TEXTURE_SURFACE_REJECTED generation=" + generation +
                    " null=" + (surface == null));
        }
        public void onOutputFault(long generation, String reason) {
            record("TEXTURE_OUTPUT_FAULT generation=" + generation + " reason=" + reason);
        }
        public void state(DisplayPolicy.Admission state) { record("PRESENTATION_STATE=" + state.name()); }
        public void surface(Surface surface) {
            synchronized (surfaceLock) { presentationSurface = surface; }
            if (surface == null) {
                record("SECONDARY_TEXTURE_SURFACE_WITHDRAWN");
                retireIntegratedSecondaryBeforeSurfaceRelease();
                displayWithdrawal.countDown();
                CountDownLatch destroyed = secondarySurfaceDestroyed;
                if (destroyed != null) destroyed.countDown();
            } else {
                record("SECONDARY_TEXTURE_SURFACE_READY displayId=" + displayId);
                CountDownLatch created = secondarySurfaceCreated;
                if (created != null) created.countDown();
            }
            maybeStart();
        }
        public void error(String operation, String exceptionType) {
            record("PRESENTATION_ERROR=" + operation + ":" + exceptionType);
        }
    }

    /** Called synchronously from the TextureView null-Surface callback. */
    private void retireIntegratedSecondaryBeforeSurfaceRelease() {
        final long receiver, streamGeneration, surfaceHandle;
        synchronized (integratedLifecycleLock) {
            receiver = integratedReceiver;
            streamGeneration = integratedSecondaryGeneration;
            surfaceHandle = integratedSecondaryHandle;
            if (receiver == 0 || integratedSecondaryRetired) {
                if (surfaceHandle > 0) NativeBridge.nativeReleaseSurface(surfaceHandle);
                integratedSecondaryHandle = 0;
                return;
            }
        }
        boolean decoderStopped = false;
        try {
            decoderStopped = NativeBridge.nativeTestProviderCloseSecondary(receiver, streamGeneration);
        } catch (RuntimeException failure) {
            record("TYPE111_SURFACE_WITHDRAW_CLOSE_ERROR=" + failure.getClass().getSimpleName());
        }
        if (!decoderStopped) {
            // Keep the receiver and native Surface handle owned so cleanup can
            // be retried or completed by final receiver teardown. A secondary
            // withdrawal failure must never close Type110 as a side effect.
            integratedSecondaryCloseResult = false;
            record("TYPE111_WITHDRAW_UNCONFIRMED=PRIMARY_PRESERVED generation=" + streamGeneration);
            return;
        }
        synchronized (integratedLifecycleLock) {
            integratedSecondaryCloseResult = true;
            integratedSecondaryRetired = true;
            if (integratedSecondaryHandle == surfaceHandle) integratedSecondaryHandle = 0;
        }
        record("TYPE111_PROVIDER_DECODER_CLOSED_BEFORE_SURFACE_RELEASE generation=" + streamGeneration);
        if (surfaceHandle > 0) NativeBridge.nativeReleaseSurface(surfaceHandle);
    }

    private void maybeStart() {
        final Surface p, s;
        synchronized(surfaceLock) {
            if(started || primarySurface==null) return;
            boolean integratedTextureCase = isIntegratedMediaCodecCase();
            s=integratedTextureCase ? presentationSurface :
                    (presentationSurface!=null?presentationSurface:fallbackSecondarySurface);
            if(s==null) return;
            started=true; p=primarySurface;
        }
        new Thread(new Runnable() { public void run() { runIntegration(p,s); } },"r7c2-integrated-test").start();
    }

    private boolean isIntegratedMediaCodecCase() {
        String value=getIntent().getStringExtra("r7c6Case");
        return "integrated-mediacodec".equals(value) || "civic-qualification-media".equals(value) ||
                "civic-primary-only-media".equals(value);
    }

    private void runPrimaryOnlyQualification(Surface primary) throws Exception {
        Api17SurfaceH264Decoder decoder = null;
        try {
            byte[] stream = rawAsset("qualification/primary.h264");
            byte[] config = Api17SurfaceH264Decoder.extractCodecConfig(stream);
            byte[][] frames = Api17SurfaceH264Decoder.extractVclFrames(stream);
            decoder = new Api17SurfaceH264Decoder(800, 480, primary, activityGeneration, config);
            long startedAt = SystemClock.elapsedRealtimeNanos();
            int submitted = 0;
            for (int i = 0; i < Math.min(6, frames.length); i++) {
                submitted += decoder.decode(frames[i], 1000L + i * 40000L, activityGeneration, 5000L);
            }
            int eos = decoder.signalEndOfStream(300000L, activityGeneration, 5000L);
            long elapsedMs = (SystemClock.elapsedRealtimeNanos() - startedAt) / 1000000L;
            focusedEvidence = "single_type110=800x480;input=" + decoder.getInputAccessUnitCount() +
                    ";decoded_output_frames=" + decoder.getOutputFrameCount() + ";decode_returns=" + submitted +
                    ";eos_outputs=" + eos + ";elapsedMs=" + elapsedMs + ";pssKb=" + Debug.getPss() +
                    ";surfaceGeometry=" + primarySurfaceGeometry;
            record("CIVIC_PRIMARY_ONLY_METRICS " + focusedEvidence);
            if (decoder.getInputAccessUnitCount() < 6 || decoder.getOutputFrameCount() < 1)
                throw new IllegalStateException("single Type110 decoder emitted no 800x480 output frames");
        } finally {
            if (decoder != null) decoder.close();
        }
    }

    private void runIntegration(Surface primary,Surface secondary) {
        int cycles=0; boolean allFrames=true; String error=runtimeFailure;
        String focusedCase=getIntent().getStringExtra("r7c6Case");
        activeTestCase=focusedCase==null?"combined":focusedCase;
        if("civic-primary-only-media".equals(focusedCase)) {
            try { runPrimaryOnlyQualification(primary); saveResult(0,null); }
            catch(Throwable t) {
                error=t.getClass().getName()+":"+String.valueOf(t.getMessage());
                Log.e(TAG,"primary-only API17 MediaCodec case failed",t); saveResult(0,error);
            } finally {
                if(secondaryHost!=null) runOnUiThread(new Runnable(){public void run(){secondaryHost.close();}});
                runOnUiThread(new Runnable(){public void run(){finish();}});
            }
            return;
        }
        if(isIntegratedMediaCodecCase()) {
            try { runIntegratedMediaCodec(primary, secondary, "civic-qualification-media".equals(focusedCase)); saveResult(0, null); }
            catch(Throwable t) {
                error=t.getClass().getName()+":"+String.valueOf(t.getMessage());
                Log.e(TAG,"integrated MediaCodec receiver case failed",t); saveResult(0,error);
            } finally {
                if(secondaryHost!=null) runOnUiThread(new Runnable(){public void run(){secondaryHost.close();}});
                runOnUiThread(new Runnable(){public void run(){finish();}});
            }
            return;
        }
        if("display-withdrawal".equals(getIntent().getStringExtra("r7dMode"))) {
            try {
                if(!displayWithdrawal.await(15,TimeUnit.SECONDS))
                    throw new IllegalStateException("selected display did not withdraw within the bounded test window");
                synchronized(surfaceLock) {
                    if(presentationSurface!=null || primarySurface==null || !primarySurface.isValid())
                        throw new IllegalStateException("secondary withdrawal failed to preserve primary Surface ownership");
                }
                record("DISPLAY_REMOVAL_WITHDRAWAL=PASS secondarySurface=null primarySurface=valid");
                focusedEvidence="secondary_surface_withdrawn=true;primary_surface_valid=true";
                saveResult(0,null);
            } catch(Throwable t) {
                error=t.getClass().getName()+":"+String.valueOf(t.getMessage());
                Log.e(TAG,"display withdrawal case failed",t); saveResult(0,error);
            } finally {
                if(secondaryHost!=null) runOnUiThread(new Runnable(){public void run(){secondaryHost.close();}});
                runOnUiThread(new Runnable(){public void run(){finish();}});
            }
            return;
        }
        if("socket-read".equals(focusedCase) || "socket-read-after-dismiss".equals(focusedCase) ||
                "primary-surface".equals(focusedCase) || "activity-destroy".equals(focusedCase)) {
            try {
                if("activity-destroy".equals(focusedCase)) {
                    runActivityDestroyDuringDualStream(primary,fixture("type110-red.h264.b64"),fixture("type111-blue.h264.b64"));
                    saveResult(0,null);
                    runOnUiThread(new Runnable() { public void run() { finish(); } });
                    return;
                }
                if("primary-surface".equals(focusedCase)) {
                    runFrameworkPrimarySurfaceDestroyRace(primary,fixture("type110-red.h264.b64"));
                }
                if("socket-read-after-dismiss".equals(focusedCase)) {
                    byte[] primaryFixture=fixture("type110-red.h264.b64");
                    byte[] secondaryFixture=fixture("type111-blue.h264.b64");
                    runFrameworkSecondarySurfaceDestroyRace(primary, primaryFixture, secondaryFixture, false);
                    runFrameworkSecondarySurfaceDestroyRace(primary, primaryFixture, secondaryFixture, true);
                }
                runNativeSocketReadShutdownRace();
            }
            catch(Throwable t) { error=t.getClass().getName()+":"+String.valueOf(t.getMessage()); Log.e(TAG,"focused socket-read case failed",t); }
            saveResult(0,error);
            runOnUiThread(new Runnable() { public void run() { finish(); } });
            return;
        }
        if ("long-run".equals(getIntent().getStringExtra("r7dMode"))) {
            try {
                runR7DLongRun(primary, secondary);
                saveResult(0, null);
            } catch (Throwable t) {
                error=t.getClass().getName()+":"+String.valueOf(t.getMessage());
                Log.e(TAG,"R7D long run failed",t);
                saveResult(0,error);
            } finally {
                if(secondaryHost!=null) runOnUiThread(new Runnable(){public void run(){secondaryHost.close();}});
                runOnUiThread(new Runnable(){public void run(){finish();}});
            }
            return;
        }
        String r7dMode=getIntent().getStringExtra("r7dMode");
        if(r7dMode!=null) {
            try {
                if("type111-restart".equals(r7dMode)) runR7DType111RestartStress(primary,secondary);
                else if("display".equals(r7dMode)) runR7DDisplayRecreation(primary,secondary);
                else if("churn".equals(r7dMode)) runR7DSessionChurn(primary,secondary);
                else if("decoder".equals(r7dMode)) runR7DDecoderStress(primary,secondary);
                else if("network".equals(r7dMode)) runR7DNetworkStress(primary,secondary);
                else throw new IllegalArgumentException("unknown R7D mode="+r7dMode);
                record("R7D_MODE="+r7dMode+" PASS"); saveResult(0,null);
            } catch(Throwable t) {
                error=t.getClass().getName()+":"+String.valueOf(t.getMessage());
                Log.e(TAG,"R7D stress mode failed: "+r7dMode,t); saveResult(0,error);
            } finally {
                if(secondaryHost!=null) runOnUiThread(new Runnable(){public void run(){secondaryHost.close();}});
                runOnUiThread(new Runnable(){public void run(){finish();}});
            }
            return;
        }
        boolean invalidSurfaceRejected=false;
        try { NativeBridge.nativeAttachSurface(null,1,110,1); }
        catch(IllegalStateException expected) { invalidSurfaceRejected=true; }
        if(!invalidSurfaceRejected) {
            saveResult(0,"JNI accepted a null Surface");
            runOnUiThread(new Runnable() { public void run() { finish(); } });
            return;
        }
        record("JNI_INVALID_SURFACE=REJECTED");
        try {
            int adapterChecks=runNonVideoAdapters();
            record("ADAPTER_CHECKS="+adapterChecks);
            byte[] h110=fixture("type110-red.h264.b64");
            byte[] h111=fixture("type111-blue.h264.b64");
            exerciseNativeSocketReceiver(primary,secondary,h110,h111);
            runNativeSocketFaultMatrix(primary,secondary,h110,h111);
            exerciseJniExceptionSeams();
            recordMemory("baseline",0);
            for(int cycle=0;cycle<100;cycle++) {
                long generation=20000L+cycle;
                int fdBeforeCycle=R7C3TestBridge.openSocketDescriptorCount();
                long oldPrimary=NativeBridge.nativeAttachSurface(primary,generation,110,generation*2);
                NativeBridge.nativeReleaseSurface(oldPrimary);
                long p=NativeBridge.nativeAttachSurface(primary,generation,110,generation*2+100000);
                long s=NativeBridge.nativeAttachSurface(secondary,generation,111,generation*2+1);
                if(p<=0 || s<=0) throw new IllegalStateException("surface attach did not return validated handles");
                boolean productionRejected=false;
                try { NativeBridge.nativeCreateReceiver(generation,p,s,false); }
                catch(IllegalStateException expected) { productionRejected=true; }
                if(!productionRejected) throw new IllegalStateException("production authority unexpectedly accepted");
                long receiver=NativeBridge.nativeCreateReceiver(generation,p,s,true);
                if(receiver<=0 || !NativeBridge.nativeSetup(receiver,generation,1100,1101,true))
                    throw new IllegalStateException("LAB receiver / SETUP path failed");
                long[] active=NativeBridge.nativeDebugResourceCounts();
                if(active.length!=8 || active[0]!=1 || active[1]!=2 || active[4]!=2 || active[5]!=2)
                    throw new IllegalStateException("active native ownership counters not dual-stream");
                int cycleAdapterChecks=runNonVideoAdapters();
                if(cycleAdapterChecks<6) throw new IllegalStateException("per-cycle audio/input/USB/auth lifecycle incomplete");
                boolean frame110=deliverFragmentedSocketFrame(receiver,generation,110,1100,h110);
                boolean frame111=deliverFragmentedSocketFrame(receiver,generation,111,1101,h111);
                if(!frame110 || !frame111) allFrames=false;
                NativeBridge.nativeDisconnect(receiver);
                NativeBridge.nativeReleaseReceiver(receiver);
                NativeBridge.nativeReleaseSurface(p);
                NativeBridge.nativeReleaseSurface(s);
                boolean staleRejected=false;
                try { NativeBridge.nativeDisconnect(receiver); } catch(IllegalStateException expected) { staleRejected=true; }
                if(!staleRejected) throw new IllegalStateException("stale JNI handle accepted");
                long[] closed=NativeBridge.nativeDebugResourceCounts();
                for(int i=0;i<closed.length;i++) if(closed[i]!=0) throw new IllegalStateException("native owner leaked counter="+i+" cycle="+cycle);
                int fdAfterCycle=R7C3TestBridge.openSocketDescriptorCount();
                if(fdAfterCycle!=fdBeforeCycle) throw new IllegalStateException("native socket FD count changed cycle="+cycle+" before="+fdBeforeCycle+" after="+fdAfterCycle);
                cycles++;
                if(cycles==1) recordMemory("post-warmup",cycles);
                if(cycles%10==0) recordMemory("cycle",cycles);
            }
            if(!allFrames) throw new IllegalStateException("generation/stream guard or H.264 Surface post failed");
            record("TYPE110_H264_ANDROID_SURFACE=PASS");
            record("TYPE111_H264_ANDROID_SURFACE=PASS");
            injectType111SurfaceLoss(primary,secondary);
            injectPrimarySurfaceLoss(primary,secondary);
            runDeterministicRaceSuite(primary,h110,h111);
            System.gc(); recordMemory("after-gc",cycles);
            record("JNI_STALE_HANDLE=REJECTED");
        } catch(Throwable t) {
            error=t.getClass().getName()+":"+String.valueOf(t.getMessage());
            Log.e(TAG,"runtime integration failed",t);
        } finally {
            if(secondaryHost!=null) runOnUiThread(new Runnable() { public void run() { secondaryHost.close(); } });
            String finalError=error;
            saveResult(cycles,finalError);
            runOnUiThread(new Runnable() { public void run() { finish(); } });
        }
    }

    /** R7D continuous synthetic dual-stream target-like load, fully offline. */
    private void runR7DLongRun(Surface primary, Surface secondary) throws Exception {
        int minutes=getIntent().getIntExtra("r7dMinutes",30);
        final int targetFps=getIntent().getIntExtra("r7dFps",30);
        if(minutes<30 || minutes>180 || targetFps<1 || targetFps>30)
            throw new IllegalArgumentException("R7D requires >=30 minutes and target FPS 1..30");
        byte[] h110=fixture("type110-red.h264.b64"), h111=fixture("type111-blue.h264.b64");
        NativeBridge.nativeDebugResourceCounts(); // Loads the JNI library before the test bridge descriptor probe.
        int fdBaseline=R7C3TestBridge.openSocketDescriptorCount();
        long generation=SystemClock.elapsedRealtimeNanos() & 0x0000ffffffffffffL;
        long p=NativeBridge.nativeAttachSurface(primary,generation,110,generation*2);
        long s=NativeBridge.nativeAttachSurface(secondary,generation,111,generation*2+1);
        long receiver=NativeBridge.nativeCreateReceiver(generation,p,s,true);
        if(!NativeBridge.nativeSetup(receiver,generation,1100,1101,true))
            throw new IllegalStateException("R7D receiver SETUP failed");
        long[] active=NativeBridge.nativeDebugResourceCounts();
        if(active.length!=8 || active[0]!=1 || active[1]!=2 || active[4]!=2 || active[5]!=2)
            throw new IllegalStateException("R7D dual-stream ownership not active");
        List<Long> t110=new ArrayList<Long>(),t111=new ArrayList<Long>(),pairLatency=new ArrayList<Long>();
        List<Long> decode110=new ArrayList<Long>(),post110=new ArrayList<Long>();
        List<Long> decode111=new ArrayList<Long>(),post111=new ArrayList<Long>();
        int frames110=0,frames111=0,failures=0;
        long start=SystemClock.elapsedRealtimeNanos(), deadline=start+TimeUnit.MINUTES.toNanos(minutes);
        long period=TimeUnit.SECONDS.toNanos(1)/targetFps, next=start;
        record("TYPE110_ACTIVE generation="+generation);
        record("TYPE111_ACTIVE generation="+generation);
        AndroidAudioAdapter audio=new AndroidAudioAdapter(this);
        try {
            if(!audio.open(48000,2,AudioFormat.ENCODING_PCM_16BIT))
                throw new IllegalStateException("R7D AudioTrack unavailable error="+audio.errorState());
            final byte[] silence=new byte[6400];
            record("AUDIO_READY=true source=synthetic-silence route=android-default");
        record("R7D_LONG_RUN_BEGIN minutes="+minutes+" targetFps="+targetFps+
                    " secondaryWidth=800 secondaryHeight=480 primaryDisplay=0 synthetic=true streams=110,111"+
                    " projectThreads="+countProjectThreads());
            while(SystemClock.elapsedRealtimeNanos()<deadline) {
                long pairStart=SystemClock.elapsedRealtimeNanos();
                long before=SystemClock.elapsedRealtimeNanos();
                if(!deliverFragmentedSocketFrame(receiver,generation,110,1100,h110)) failures++;
                long after=SystemClock.elapsedRealtimeNanos(); t110.add(Long.valueOf(after-before));
                long[] timing110=R7C3TestBridge.lastFrameLatencies(receiver);
                if(timing110==null||timing110.length!=2)throw new IllegalStateException("missing Type110 decode/post timings");
                decode110.add(Long.valueOf(timing110[0]));post110.add(Long.valueOf(timing110[1]));
                if(!deliverFragmentedSocketFrame(receiver,generation,111,1101,h111)) failures++;
                long pairEnd=SystemClock.elapsedRealtimeNanos(); t111.add(Long.valueOf(pairEnd-after));
                long[] timing111=R7C3TestBridge.lastFrameLatencies(receiver);
                if(timing111==null||timing111.length!=2)throw new IllegalStateException("missing Type111 decode/post timings");
                decode111.add(Long.valueOf(timing111[0]));post111.add(Long.valueOf(timing111[1]));
                int audioWritten=0;
                while(audioWritten<silence.length) {
                    int wrote=audio.write(silence,audioWritten,silence.length-audioWritten);
                    if(wrote<=0) throw new IllegalStateException("R7D AudioTrack write failed="+wrote);
                    audioWritten+=wrote;
                }
                pairLatency.add(Long.valueOf(pairEnd-pairStart)); frames110++; frames111++;
                if(failures!=0) throw new IllegalStateException("R7D dual-stream frame delivery failed");
                next+=period;
                long now=SystemClock.elapsedRealtimeNanos();
                if(now<next) SystemClock.sleep(Math.max(1,(next-now)/1000000L));
                else next=now;
                if(frames110%300==0) {
                    long[] counts=NativeBridge.nativeDebugResourceCounts();
                    int fds=R7C3TestBridge.openSocketDescriptorCount();
                    long expectedSlots=(SystemClock.elapsedRealtimeNanos()-start)/period;
                    long missedSlots=Math.max(0,expectedSlots-frames110);
                    record("R7D_LONG_RUN_SAMPLE elapsedMs="+((SystemClock.elapsedRealtimeNanos()-start)/1000000L)+
                            " frame110="+frames110+" frame111="+frames111+" missedTargetSlots="+missedSlots+
                            " native="+java.util.Arrays.toString(counts)+" fds="+fds+
                            " pssKb="+Debug.getPss()+" nativeHeap="+Debug.getNativeHeapAllocatedSize()+
                            " javaThreads="+Thread.activeCount()+" projectThreads="+countProjectThreads());
                }
            }
        } finally {
            audio.close();
            NativeBridge.nativeDisconnect(receiver); NativeBridge.nativeReleaseReceiver(receiver);
            NativeBridge.nativeReleaseSurface(p); NativeBridge.nativeReleaseSurface(s);
        }
        long elapsed=SystemClock.elapsedRealtimeNanos()-start;
        long[] closed=NativeBridge.nativeDebugResourceCounts();
        int fdAfter=R7C3TestBridge.openSocketDescriptorCount();
        long expectedSlots=elapsed/period;
        long missedSlots=Math.max(0,expectedSlots-Math.min(frames110,frames111));
        for(int i=0;i<closed.length;i++) if(closed[i]!=0)
            throw new IllegalStateException("R7D owner remained after long run index="+i);
        if(fdAfter!=fdBaseline) throw new IllegalStateException("R7D socket FD delta="+(fdAfter-fdBaseline)+
                " baseline="+fdBaseline+" after="+fdAfter);
        record("R7D_LONG_RUN_METRICS elapsedMs="+(elapsed/1000000L)+" frame110="+frames110+
                " frame111="+frames111+" effectiveFps="+String.format(java.util.Locale.US,"%.3f",frames110/(elapsed/1e9))+
                " targetFps="+targetFps+" missedTargetSlots="+missedSlots+" failures="+failures+
                " socketToPost110Ns="+latencySummary(t110)+" socketToPost111Ns="+latencySummary(t111)+
                " decode110Ns="+latencySummary(decode110)+" decode111Ns="+latencySummary(decode111)+
                " post110Ns="+latencySummary(post110)+" post111Ns="+latencySummary(post111)+
                " mediaToDisplayPairNs="+latencySummary(pairLatency)+
                " queueDepth=0 decoderResets=0 surfaceRecreates=0");
        record("R7D_LONG_RUN_CLEANUP native="+java.util.Arrays.toString(closed)+" fdCount="+fdAfter+
                " fdBaseline="+fdBaseline+" fdDelta="+(fdAfter-fdBaseline)+
                " javaThreads="+Thread.activeCount()+" projectThreads="+countProjectThreads()+
                " raceControllerIdle="+R7C6TestBridge.raceControllerIdle());
        record("RESTORED=true phase=long-run-cleanup");
        if(elapsed<TimeUnit.MINUTES.toNanos(30) || frames110==0 || frames111==0)
            throw new IllegalStateException("R7D long run did not meet 30-minute acceptance");
        record("R7D_LONG_RUN=PASS");
    }

    private static String latencySummary(List<Long> samples) {
        if(samples.isEmpty()) return "empty";
        List<Long> sorted=new ArrayList<Long>(samples); Collections.sort(sorted);
        long min=sorted.get(0).longValue(), max=sorted.get(sorted.size()-1).longValue();
        long median=sorted.get(sorted.size()/2).longValue();
        long p95=sorted.get(Math.min(sorted.size()-1,(int)Math.ceil(sorted.size()*0.95)-1)).longValue();
        return min+"/"+median+"/"+p95+"/"+max;
    }

    private static int countProjectThreads() {
        Thread[] threads=new Thread[Math.max(16,Thread.activeCount()*2+8)];
        int count=Thread.enumerate(threads),owned=0;
        for(int i=0;i<count;i++) if(threads[i]!=null && threads[i].isAlive() &&
                (threads[i].getName().startsWith("r7c") || threads[i].getName().startsWith("r7d"))) owned++;
        return owned;
    }

    private void runR7DType111RestartStress(Surface primary,Surface secondary) throws Exception {
        final long generation=SystemClock.elapsedRealtimeNanos() & 0x0000ffffffffffffL;
        byte[] h110=fixture("type110-red.h264.b64"),h111=fixture("type111-blue.h264.b64");
        long p=NativeBridge.nativeAttachSurface(primary,generation,110,generation*2);
        long s=NativeBridge.nativeAttachSurface(secondary,generation,111,generation*2+1);
        long receiver=NativeBridge.nativeCreateReceiver(generation,p,s,true);
        if(!NativeBridge.nativeSetup(receiver,generation,1100,1101,false))
            throw new IllegalStateException("Type110 persistent SETUP failed");
        record("TYPE110_ACTIVE generation="+generation);
        record("SECONDARY_CLEARED generation="+generation);
        int restarts=0;
        try {
            for(int i=0;i<100;i++) {
                if(!deliverFragmentedSocketFrame(receiver,generation,110,1100,h110))
                    throw new IllegalStateException("Type110 continuity failed before restart "+i);
                if(!R7C6TestBridge.setupStream(receiver,generation,111,1101))
                    throw new IllegalStateException("Type111 setup failed at restart "+i);
                if(!deliverFragmentedSocketFrame(receiver,generation,111,1101,h111))
                    throw new IllegalStateException("Type111 frame failed at restart "+i);
                NativeBridge.nativeClearSurface(s,generation);
                R7C6TestBridge.closeStream(receiver,111);
                long[] during=NativeBridge.nativeDebugResourceCounts();
                if(during[0]!=1 || during[4]!=1 || during[5]!=1)
                    throw new IllegalStateException("Type111 owners survived restart close "+i+
                            " counters="+java.util.Arrays.toString(during));
                if(!deliverFragmentedSocketFrame(receiver,generation,110,1100,h110))
                    throw new IllegalStateException("Type110 continuity failed after restart "+i);
                restarts++;
                assertRaceIdle("type111-restart-"+restarts);
                if(restarts%10==0) record("R7D_TYPE111_RESTART_PROGRESS cycles="+restarts+
                        " type110ContinuityFrames="+(2*restarts)+" secondaryCleared=true");
            }
        } finally {
            NativeBridge.nativeDisconnect(receiver);NativeBridge.nativeReleaseReceiver(receiver);
            NativeBridge.nativeReleaseSurface(p);NativeBridge.nativeReleaseSurface(s);
        }
        requireNativeZero("Type111 restart stress");
        record("R7D_TYPE111_RESTARTS=PASS cycles="+restarts+" type110ContinuityFrames="+(2*restarts));
    }

    private void runR7DDisplayRecreation(Surface primary,Surface secondary) throws Exception {
        byte[] h110=fixture("type110-red.h264.b64"),h111=fixture("type111-blue.h264.b64");
        if(presentationSurface==null || secondaryHost==null) throw new IllegalStateException("Presentation unavailable");
        record("SECONDARY_DISPLAY_ENUMERATED id="+secondaryDisplay.getDisplayId());
        int surfaceCycles=0,presentationCycles=0;
        for(int i=0;i<25;i++) {
            runFrameworkSecondarySurfaceDestroyRace(primary,h110,h111,false);
            surfaceCycles++; assertRaceIdle("display-surface-recreate-"+surfaceCycles);
            runFrameworkSecondarySurfaceDestroyRace(primary,h110,h111,true);
            presentationCycles++; assertRaceIdle("display-presentation-recreate-"+presentationCycles);
            recreateSecondaryPresentation();
            if(presentationSurface==null) throw new IllegalStateException("Presentation reattach lost Surface");
        }
        record("R7D_DISPLAY_RECREATION=PASS surfaceCycles="+surfaceCycles+
                " presentationCycles="+presentationCycles+" type110Continuity=true");
    }

    private void runR7DSessionChurn(Surface primary,Surface secondary) throws Exception {
        byte[] h110=fixture("type110-red.h264.b64"),h111=fixture("type111-blue.h264.b64");
        NativeBridge.nativeDebugResourceCounts(); // Ensure test JNI counters share a loaded library.
        int fdBaseline=R7C3TestBridge.openSocketDescriptorCount();
        for(int cycle=1;cycle<=500;cycle++) {
            long generation=500000L+cycle;
            long p=NativeBridge.nativeAttachSurface(primary,generation,110,generation*2);
            long s=NativeBridge.nativeAttachSurface(secondary,generation,111,generation*2+1);
            long receiver=NativeBridge.nativeCreateReceiver(generation,p,s,true);
            if(!NativeBridge.nativeSetup(receiver,generation,1100,1101,true))
                throw new IllegalStateException("session SETUP failed cycle="+cycle);
            if(!NativeBridge.nativeTestIngestSyntheticPacket(receiver,generation,packet(generation,110,1100,h110)) ||
                    !NativeBridge.nativeTestIngestSyntheticPacket(receiver,generation,packet(generation,111,1101,h111)))
                throw new IllegalStateException("session media post failed cycle="+cycle);
            NativeBridge.nativeDisconnect(receiver);NativeBridge.nativeReleaseReceiver(receiver);
            NativeBridge.nativeReleaseSurface(p);NativeBridge.nativeReleaseSurface(s);
            long[] counts=NativeBridge.nativeDebugResourceCounts();
            for(int i=0;i<counts.length;i++)if(counts[i]!=0)
                throw new IllegalStateException("session owner leak cycle="+cycle+" index="+i);
            int fds=R7C3TestBridge.openSocketDescriptorCount();
            if(fds!=fdBaseline)throw new IllegalStateException("session FD leak cycle="+cycle+" baseline="+fdBaseline+" now="+fds);
            if(cycle%50==0)record("R7D_SESSION_CHURN_PROGRESS cycles="+cycle+
                    " native="+java.util.Arrays.toString(counts)+" fds="+fds+" fdBaseline="+fdBaseline+" fdDelta="+(fds-fdBaseline)+
                    " pssKb="+Debug.getPss()+" nativeHeap="+Debug.getNativeHeapAllocatedSize()+
                    " javaThreads="+Thread.activeCount()+" projectThreads="+countProjectThreads());
        }
        record("R7D_SESSION_CHURN=PASS cycles=500 nativeZeroEveryCycle=true fdBaselineUnchangedEveryCycle=true fdBaseline="+fdBaseline);
    }

    private void runR7DDecoderStress(Surface primary,Surface secondary) throws Exception {
        byte[] h110=fixture("type110-red.h264.b64"),h111=fixture("type111-blue.h264.b64");
        byte[] malformed=new byte[]{0,0,0,1,0x7f,0x7f,0x7f,0x00};
        byte[] truncated=new byte[]{0,0,0,1,0x65,0x00,0x00};
        int recovered=0, truncatedRejected=0, decoderRecreated=0;
        for(int i=0;i<25;i++) {
            long generation=600000L+i;
            long p=NativeBridge.nativeAttachSurface(primary,generation,110,generation*2);
            long s=NativeBridge.nativeAttachSurface(secondary,generation,111,generation*2+1);
            long receiver=NativeBridge.nativeCreateReceiver(generation,p,s,true);
            if(!NativeBridge.nativeSetup(receiver,generation,1100,1101,true))throw new IllegalStateException("decoder SETUP failed");
            if(!NativeBridge.nativeTestIngestSyntheticPacket(receiver,generation,packet(generation,110,1100,h110)))
                throw new IllegalStateException("repeated Type110 IDR failed");
            if(i%5==0 || i==1) {
                byte[] invalid=i==1?truncated:malformed;
                boolean bad=NativeBridge.nativeTestIngestSyntheticPacket(receiver,generation,packet(generation,111,1101,invalid));
                if(bad)throw new IllegalStateException(i==1?"truncated Type111 NAL unexpectedly decoded":"malformed Type111 NAL unexpectedly decoded");
                if(i==1)truncatedRejected++;
                if(!NativeBridge.nativeTestIngestSyntheticPacket(receiver,generation,packet(generation,110,1100,h110)))
                    throw new IllegalStateException("Type110 did not recover after Type111 decoder failure");
                if(!R7C6TestBridge.setupStream(receiver,generation,111,1101) ||
                        !NativeBridge.nativeTestIngestSyntheticPacket(receiver,generation,packet(generation,111,1101,h111)))
                    throw new IllegalStateException("Type111 decoder could not restart after malformed input");
                decoderRecreated++;
                recovered++;
            } else if(!NativeBridge.nativeTestIngestSyntheticPacket(receiver,generation,packet(generation,111,1101,h111)))
                throw new IllegalStateException("Type111 decoder restart failed");
            NativeBridge.nativeDisconnect(receiver);NativeBridge.nativeReleaseReceiver(receiver);
            NativeBridge.nativeReleaseSurface(p);NativeBridge.nativeReleaseSurface(s);
            requireNativeZero("decoder stress cycle "+i);
        }
        record("R7D_DECODER_STRESS=PASS idr=25 malformedType111="+(recovered-truncatedRejected)+
                " truncatedType111="+truncatedRejected+" type110Isolation=PASS type111DecoderRecreated="+decoderRecreated);
    }

    private void runR7DNetworkStress(Surface primary,Surface secondary) throws Exception {
        byte[] h110=fixture("type110-red.h264.b64"),h111=fixture("type111-blue.h264.b64");
        runNativeSocketFaultMatrix(primary,secondary,h110,h111);
        int reconnects=0;
        for(int i=0;i<25;i++) {
            long generation=700000L+i;
            long p=NativeBridge.nativeAttachSurface(primary,generation,110,generation*2);
            long s=NativeBridge.nativeAttachSurface(secondary,generation,111,generation*2+1);
            long receiver=NativeBridge.nativeCreateReceiver(generation,p,s,true);
            try {
                if(!NativeBridge.nativeSetup(receiver,generation,1100,1101,true))
                    throw new IllegalStateException("network reconnect SETUP failed");
                if(!deliverFragmentedSocketFrame(receiver,generation,110,1100,h110) ||
                        !deliverFragmentedSocketFrame(receiver,generation,111,1101,h111))
                    throw new IllegalStateException("network reconnect frame failed");
                reconnects++;
                if(reconnects%5==0) record("R7D_NETWORK_RECONNECT_PROGRESS cycles="+reconnects+" type110=PASS type111=PASS");
            } finally {
                NativeBridge.nativeDisconnect(receiver);NativeBridge.nativeReleaseReceiver(receiver);
                NativeBridge.nativeReleaseSurface(p);NativeBridge.nativeReleaseSurface(s);
            }
            requireNativeZero("network reconnect "+i);
            assertRaceIdle("network-reconnect-"+reconnects);
        }
        record("R7D_NETWORK_RECOVERY=PASS faults=timeout,peer-close,refusal,fragmentation,reconnect,rapid-reconnect reconnects="+reconnects+
                " scopes=TYPE111_LOCAL,TYPE110_GLOBAL");
    }

    private void injectType111SurfaceLoss(Surface primary,Surface secondary) throws Exception {
        long generation=30110;
        byte[] h110=fixture("type110-red.h264.b64"), h111=fixture("type111-blue.h264.b64");
        long p=NativeBridge.nativeAttachSurface(primary,generation,110,7001);
        long s=NativeBridge.nativeAttachSurface(secondary,generation,111,7002);
        long receiver=NativeBridge.nativeCreateReceiver(generation,p,s,true);
        if(!NativeBridge.nativeSetup(receiver,generation,1100,1101,true)) throw new IllegalStateException("Type111 fault SETUP failed");
        NativeBridge.nativeReleaseSurface(s); // Invalidates only the secondary native sink.
        boolean primaryBefore=NativeBridge.nativeTestIngestSyntheticPacket(receiver,generation,packet(generation,110,1100,h110));
        boolean secondaryDelivered=NativeBridge.nativeTestIngestSyntheticPacket(receiver,generation,packet(generation,111,1101,h111));
        long[] isolated=NativeBridge.nativeDebugResourceCounts();
        boolean primaryAfter=NativeBridge.nativeTestIngestSyntheticPacket(receiver,generation,packet(generation,110,1100,h110));
        if(!primaryBefore || secondaryDelivered || !primaryAfter || isolated[0]!=1 || isolated[1]!=1 || isolated[5]!=1)
            throw new IllegalStateException("Type111 native surface loss was not isolated from Type110");
        NativeBridge.nativeDisconnect(receiver); NativeBridge.nativeReleaseReceiver(receiver); NativeBridge.nativeReleaseSurface(p);
        requireNativeZero("Type111 surface-loss cleanup");
        record("TYPE111_SURFACE_LOSS=STREAM_LOCAL_TYPE110_RETAINED");
    }

    private void injectPrimarySurfaceLoss(Surface primary,Surface secondary) throws Exception {
        long generation=30111;
        byte[] h110=fixture("type110-red.h264.b64");
        long p=NativeBridge.nativeAttachSurface(primary,generation,110,7101);
        long s=NativeBridge.nativeAttachSurface(secondary,generation,111,7102);
        long receiver=NativeBridge.nativeCreateReceiver(generation,p,s,true);
        if(!NativeBridge.nativeSetup(receiver,generation,1100,1101,true)) throw new IllegalStateException("primary-fault SETUP failed");
        NativeBridge.nativeReleaseSurface(p);
        boolean primaryDelivered=NativeBridge.nativeTestIngestSyntheticPacket(receiver,generation,packet(generation,110,1100,h110));
        long[] closed=NativeBridge.nativeDebugResourceCounts();
        if(primaryDelivered || closed[0]!=1 || closed[1]!=1 || closed[4]!=0 || closed[5]!=0)
            throw new IllegalStateException("Type110 failure did not close session streams");
        NativeBridge.nativeDisconnect(receiver); NativeBridge.nativeReleaseReceiver(receiver); NativeBridge.nativeReleaseSurface(s);
        requireNativeZero("Type110 session-global cleanup");
        record("TYPE110_SURFACE_LOSS=SESSION_GLOBAL_CLOSED");
    }

    private static void requireNativeZero(String operation) {
        long[] counts=NativeBridge.nativeDebugResourceCounts();
        for(int i=0;i<counts.length;i++) if(counts[i]!=0)
            throw new IllegalStateException(operation+" retained native counter="+i);
    }

    private void recordMemory(String phase,int cycle) {
        record("MEMORY phase="+phase+" cycle="+cycle+" pssKb="+Debug.getPss()+
                " nativeHeapAllocatedBytes="+Debug.getNativeHeapAllocatedSize());
    }

    private int runNonVideoAdapters() throws Exception {
        int checks=0;
        Set<String> allow=new HashSet<String>(); allow.add("TOUCH:1:7");
        InputBridge input=new InputBridge(allow);
        if(!input.accept(new InputBridge.Event(1,InputBridge.Kind.TOUCH,7,1,1,55),55) ||
           input.accept(new InputBridge.Event(1,InputBridge.Kind.STEERING,999,1,2,55),55) ||
           input.accept(new InputBridge.Event(1,InputBridge.Kind.TOUCH,7,1,3,56),55)) throw new IllegalStateException("input allowlist/generation check failed");
        checks++;
        SessionBoundaries.Iap2Transport iap2=new SessionBoundaries.UnavailableIap2();
        SessionBoundaries.AuthenticationAuthority authority=SessionBoundaries.AndroidAuthenticationAdapter.unavailableHondaDefault();
        if(iap2.ready() || authority.authenticate(55) || authority.genuineAuthority() || new MediaTransports.CarPlayMediaTransport().ready())
            throw new IllegalStateException("production transport/authentication must fail closed");
        checks++;
        AndroidUsbTransport usb=new AndroidUsbTransport(this);
        Map<String,android.hardware.usb.UsbDevice> devices=usb.discover();
        if(!devices.isEmpty()) throw new IllegalStateException("unexpected physical USB device in emulator-only test");
        usb.close(); record("USB_MANAGER=AVAILABLE devices="+devices.size()+" deviceReady="+(!devices.isEmpty())); checks++;
        AndroidAudioAdapter audio=new AndroidAudioAdapter(this);
        if(audio.open(44100,2,AudioFormat.ENCODING_PCM_16BIT)) {
            byte[] pcm=new byte[4096];
            if(audio.write(pcm,0,pcm.length)<0) throw new IllegalStateException("AudioTrack bounded PCM write failed");
            audio.pause(); audio.resume(); audio.flush(); audio.close(); audio.close();
            record("AUDIOTRACK=OPEN_WRITE_PAUSE_RESUME_FLUSH_CLOSE");
        } else record("AUDIOTRACK=UNAVAILABLE error="+audio.errorState());
        checks++;
        exerciseLoopback(); checks++;
        final boolean[] active={false};
        ProcessLifecycleAdapter lifecycle=new ProcessLifecycleAdapter();
        ProcessLifecycleAdapter.Receiver receiver=new ProcessLifecycleAdapter.Receiver() {
            public boolean start() { active[0]=true; return true; }
            public void disconnect() { active[0]=false; }
            public void stop() { active[0]=false; }
            public boolean active() { return active[0]; }
        };
        if(!lifecycle.start(receiver) || !lifecycle.activate()) throw new IllegalStateException("process lifecycle start failed");
        lifecycle.own(new ProcessLifecycleAdapter.OwnedResource() {
            public String name() { return "test-owned"; }
            public boolean closeAndVerify() { return true; }
        });
        if(!lifecycle.stop(receiver) || lifecycle.state()!=ProcessLifecycleAdapter.State.STOPPED || active[0])
            throw new IllegalStateException("process lifecycle restoration failed");
        checks++;
        return checks;
    }

    private static void exerciseLoopback() throws Exception {
        final ServerSocket server=new ServerSocket(0,1,java.net.InetAddress.getByName("127.0.0.1"));
        server.setSoTimeout(3000);
        final CountDownLatch served=new CountDownLatch(1);
        final Throwable[] failure=new Throwable[1];
        Thread t=new Thread(new Runnable() { public void run() {
            try { Socket s=server.accept(); s.setSoTimeout(3000); int v=s.getInputStream().read(); if(v!=0x5a) throw new IllegalStateException("loopback payload mismatch"); s.getOutputStream().write(new byte[]{1,2,3}); s.close(); }
            catch(Throwable e) { failure[0]=e; } finally { served.countDown(); }
        }},"r7c2-loopback");
        t.start(); Socket client=new Socket("127.0.0.1",server.getLocalPort()); client.setSoTimeout(3000);
        client.getOutputStream().write(0x5a); byte[] response=new byte[3]; int n=client.getInputStream().read(response); client.close(); server.close();
        if(n!=3 || response[0]!=1 || response[2]!=3 || !served.await(3,TimeUnit.SECONDS) || failure[0]!=null)
            throw new IllegalStateException("bounded emulator loopback test failed");
    }

    private void exerciseNativeSocketReceiver(Surface primary, Surface secondary, byte[] h264, byte[] h264Secondary) throws Exception {
        final long generation=30200;
        long p=NativeBridge.nativeAttachSurface(primary,generation,110,8101);
        long s=NativeBridge.nativeAttachSurface(secondary,generation,111,8102);
        long receiver=NativeBridge.nativeCreateReceiver(generation,p,s,true);
        if(!NativeBridge.nativeSetup(receiver,generation,1100,1101,true)) throw new IllegalStateException("socket receiver SETUP failed");
        int fdBefore=R7C3TestBridge.openSocketDescriptorCount();
        boolean primaryFrame=deliverFragmentedSocketFrame(receiver,generation,110,1100,h264);
        boolean secondaryFrame=deliverFragmentedSocketFrame(receiver,generation,111,1101,h264Secondary);
        if(!primaryFrame || !secondaryFrame) throw new IllegalStateException("native socket LAB frame did not reach both ReceiverGeneration streams");
        record("R7C3_SOCKET_TYPE110_TYPE111_DUAL_SURFACES=PASS");
        NativeBridge.nativeDisconnect(receiver); record("R7C3_SOCKET_DISCONNECTED");
        NativeBridge.nativeReleaseReceiver(receiver); record("R7C3_SOCKET_RECEIVER_RELEASED");
        NativeBridge.nativeReleaseSurface(p); record("R7C3_SOCKET_PRIMARY_RELEASED");
        NativeBridge.nativeReleaseSurface(s); record("R7C3_SOCKET_SECONDARY_RELEASED");
        requireNativeZero("native socket receiver cleanup");
        int fdAfter=R7C3TestBridge.openSocketDescriptorCount();
        if(fdAfter!=fdBefore) throw new IllegalStateException("socket descriptor set did not return to baseline: before="+fdBefore+" after="+fdAfter);
        record("NATIVE_POSIX_SOCKET_JNI_RECEIVER=PASS protocol=LAB_LOOPBACK fdBefore="+fdBefore+" fdAfter="+fdAfter);
    }

    private void runNativeSocketFaultMatrix(Surface primary,Surface secondary,byte[] h110,byte[] h111)throws Exception{
        long generation=30300;
        runType111SocketFault("timeout",primary,secondary,generation,null,0,true,h110); generation++;
        runType111SocketFault("peer-close",primary,secondary,generation,null,0,false,h110); generation++;
        runType111SocketFault("malformed",primary,secondary,generation,badTypeFrame(generation,111,1101),0,false,h110); generation++;
        runType111SocketFault("truncated-header",primary,secondary,generation,new byte[]{1,2,3,4},0,false,h110); generation++;
        runType111SocketFault("truncated-payload",primary,secondary,generation,concat(socketHeader(generation,111,1101,100),new byte[]{7,8}),0,false,h110); generation++;
        runType111SocketFault("zero-payload",primary,secondary,generation,socketHeader(generation,111,1101,0),0,false,h110); generation++;
        runType111SocketFault("oversized",primary,secondary,generation,socketHeader(generation,111,1101,2*1024*1024+1),0,false,h110); generation++;
        runType111SocketFault("wrong-stream",primary,secondary,generation,packet(generation,110,1100,h110),0,false,h110); generation++;
        runType111SocketFault("wrong-generation",primary,secondary,generation,packet(generation-1,111,1101,h111),0,false,h110); generation++;
        runType111Refusal(primary,secondary,generation,h110); generation++;
        runType110SocketFailure(primary,secondary,generation);
        record("NATIVE_SOCKET_FAULT_MATRIX=PASS timeout refusal peer_close malformed truncated_header truncated_payload zero oversized wrong_stream wrong_generation type111_isolation type110_global");
        record("NATIVE_SOCKET_PORT_COLLISION=NOT_APPLICABLE adapter_is_client_only_and_binds_ephemeral_local_port");
    }

    private void runType111SocketFault(String name,Surface primary,Surface secondary,long generation,
            final byte[] wire,final int sendCount,final boolean holdOpen,byte[] h110)throws Exception{
        final long p=NativeBridge.nativeAttachSurface(primary,generation,110,generation*2);
        final long s=NativeBridge.nativeAttachSurface(secondary,generation,111,generation*2+1);
        final long receiver=NativeBridge.nativeCreateReceiver(generation,p,s,true);
        if(!NativeBridge.nativeSetup(receiver,generation,1100,1101,true))throw new IllegalStateException(name+" SETUP failed");
        int fdBefore=R7C3TestBridge.openSocketDescriptorCount();
        final ServerSocket server=new ServerSocket(0,1,java.net.InetAddress.getByName("127.0.0.1"));
        server.setSoTimeout(5000);
        final Throwable[] peerFailure={null};
        Thread peer=new Thread(new Runnable(){public void run(){
            try{
                Socket socket=server.accept();
                if(wire!=null){OutputStream out=socket.getOutputStream();int count=sendCount<=0?wire.length:Math.min(sendCount,wire.length);out.write(wire,0,count);out.flush();socket.shutdownOutput();}
                else if(holdOpen){while(socket.getInputStream().read()>=0){}}
                socket.close();
            }catch(Throwable t){peerFailure[0]=t;}
        }},"r7c7-socket-fault-"+name);
        peer.start();
        boolean delivered=R7C3TestBridge.receiveSocketFrame(receiver,generation,"127.0.0.1",server.getLocalPort(),
                holdOpen?1500:3000,111);
        peer.join(5000);server.close();
        if(peer.isAlive()||peerFailure[0]!=null)throw new IllegalStateException(name+" peer did not finish cleanly");
        if(delivered)throw new IllegalStateException(name+" Type111 fault was accepted");
        long[] counts=NativeBridge.nativeDebugResourceCounts();
        if(counts[0]!=1||counts[4]!=1||counts[5]!=1)throw new IllegalStateException(name+" failure escaped Type111 scope: "+java.util.Arrays.toString(counts));
        NativeBridge.nativeClearSurface(s,generation);
        if(!deliverFragmentedSocketFrame(receiver,generation,110,1100,h110))throw new IllegalStateException(name+" fault interrupted Type110 follow-up socket frame");
        int fdAfter=R7C3TestBridge.openSocketDescriptorCount();
        if(fdAfter!=fdBefore)throw new IllegalStateException(name+" leaked socket descriptor before="+fdBefore+" after="+fdAfter);
        NativeBridge.nativeDisconnect(receiver);NativeBridge.nativeReleaseReceiver(receiver);
        NativeBridge.nativeReleaseSurface(p);NativeBridge.nativeReleaseSurface(s);requireNativeZero(name+" cleanup");
        record("SOCKET_FAULT="+name+" scope=TYPE111_LOCAL type110_followup=PASS fdZero=PASS");
    }

    private void runType111Refusal(Surface primary,Surface secondary,long generation,byte[] h110)throws Exception{
        ServerSocket probe=new ServerSocket(0,1,java.net.InetAddress.getByName("127.0.0.1"));
        int port=probe.getLocalPort();probe.close();
        long p=NativeBridge.nativeAttachSurface(primary,generation,110,generation*2);
        long s=NativeBridge.nativeAttachSurface(secondary,generation,111,generation*2+1);
        long receiver=NativeBridge.nativeCreateReceiver(generation,p,s,true);
        if(!NativeBridge.nativeSetup(receiver,generation,1100,1101,true))throw new IllegalStateException("refusal SETUP failed");
        boolean delivered=R7C3TestBridge.receiveSocketFrame(receiver,generation,"127.0.0.1",port,3000,111);
        long[] counts=NativeBridge.nativeDebugResourceCounts();
        if(delivered||counts[4]!=1||counts[5]!=1)throw new IllegalStateException("connection refusal did not remain Type111-local");
        if(!deliverFragmentedSocketFrame(receiver,generation,110,1100,h110))throw new IllegalStateException("Type110 failed after Type111 refusal");
        NativeBridge.nativeDisconnect(receiver);NativeBridge.nativeReleaseReceiver(receiver);
        NativeBridge.nativeReleaseSurface(p);NativeBridge.nativeReleaseSurface(s);requireNativeZero("refusal cleanup");
        record("SOCKET_FAULT=refusal scope=TYPE111_LOCAL type110_followup=PASS");
    }

    private void runType110SocketFailure(Surface primary,Surface secondary,long generation)throws Exception{
        long p=NativeBridge.nativeAttachSurface(primary,generation,110,generation*2);
        long s=NativeBridge.nativeAttachSurface(secondary,generation,111,generation*2+1);
        long receiver=NativeBridge.nativeCreateReceiver(generation,p,s,true);
        if(!NativeBridge.nativeSetup(receiver,generation,1100,1101,true))throw new IllegalStateException("Type110 failure SETUP failed");
        ServerSocket probe=new ServerSocket(0,1,java.net.InetAddress.getByName("127.0.0.1"));
        int port=probe.getLocalPort();probe.close();
        boolean delivered=R7C3TestBridge.receiveSocketFrame(receiver,generation,"127.0.0.1",port,3000,110);
        long[] counts=NativeBridge.nativeDebugResourceCounts();
        if(delivered||counts[4]!=0||counts[5]!=0)throw new IllegalStateException("Type110 transport fault did not close the session");
        NativeBridge.nativeReleaseReceiver(receiver);NativeBridge.nativeReleaseSurface(p);NativeBridge.nativeReleaseSurface(s);
        requireNativeZero("Type110 socket failure cleanup");
        record("SOCKET_FAULT=Type110-refusal scope=SESSION_GLOBAL");
    }

    private static byte[] socketHeader(long generation,int stream,int connection,int length){
        byte[] header=packet(generation,stream,connection,new byte[]{1});
        header[11]=(byte)(length>>>24);header[12]=(byte)(length>>>16);header[13]=(byte)(length>>>8);header[14]=(byte)length;
        return java.util.Arrays.copyOf(header,15);
    }

    private static byte[] badTypeFrame(long generation,int stream,int connection){
        byte[] frame=packet(generation,stream,connection,new byte[]{1});frame[8]=99;return frame;
    }

    private static byte[] concat(byte[] a,byte[] b){
        byte[] joined=java.util.Arrays.copyOf(a,a.length+b.length);System.arraycopy(b,0,joined,a.length,b.length);return joined;
    }

    private boolean deliverFragmentedSocketFrame(final long receiver, final long generation,
            final int stream, final int connection, final byte[] h264) throws Exception {
        final byte[] frame=packet(generation,stream,connection,h264);
        final ServerSocket server=new ServerSocket(0,1,java.net.InetAddress.getByName("127.0.0.1"));
        server.setSoTimeout(3000);
        final Throwable[] peerFailure=new Throwable[1];
        Thread peer=new Thread(new Runnable() { public void run() {
            try {
                Socket accepted=server.accept(); accepted.setSoTimeout(3000);
                OutputStream out=accepted.getOutputStream();
                // Fragment the envelope/body to exercise adapter exact reads.
                for(int i=0;i<frame.length;i+=37) { int n=Math.min(37,frame.length-i); out.write(frame,i,n); out.flush(); }
                accepted.shutdownOutput(); accepted.close();
            } catch(Throwable t) { peerFailure[0]=t; }
        }},"r7c3-native-socket-peer-"+stream);
        peer.start();
        boolean accepted=R7C3TestBridge.receiveSocketFrame(receiver,generation,"127.0.0.1",server.getLocalPort(),3000,stream);
        peer.join(4000);
        server.close();
        record("R7C3_SOCKET_STREAM="+stream+" JNI_RETURN="+accepted+" PEER_JOINED="+(!peer.isAlive()));
        if(peer.isAlive() || peerFailure[0]!=null) throw new IllegalStateException("native socket peer failed for stream="+stream);
        return accepted;
    }

    private void exerciseJniExceptionSeams() {
        boolean pending=false;
        try { R7C3TestBridge.pendingExceptionProbe(); }
        catch(IllegalArgumentException expected) { pending=expected.getMessage().contains("R7C3 pending-exception probe"); }
        if(!pending) throw new IllegalStateException("JNI-created pending exception was not preserved");
        boolean lookup=false;
        try { R7C3TestBridge.lookupFailureProbe(); }
        catch(Throwable expected) {
            lookup=expected instanceof ClassNotFoundException || expected instanceof NoClassDefFoundError;
            record("JNI_LOOKUP_EXCEPTION_TYPE="+expected.getClass().getName());
        }
        if(!lookup) throw new IllegalStateException("JNI lookup exception was not preserved");
        record("JNI_PENDING_EXCEPTION=PASS JNI_LOOKUP_FAILURE=PASS");
    }

    private byte[] fixture(String name) throws Exception {
        InputStream in=getAssets().open(name); ByteArrayOutputStream out=new ByteArrayOutputStream(); byte[] b=new byte[1024]; int n;
        while((n=in.read(b))!=-1) { if(out.size()+n>16384) throw new IllegalStateException("fixture limit exceeded"); out.write(b,0,n); }
        in.close(); return Base64.decode(out.toByteArray(),Base64.DEFAULT);
    }

    private byte[] rawAsset(String name) throws Exception {
        InputStream in=getAssets().open(name); ByteArrayOutputStream out=new ByteArrayOutputStream(); byte[] b=new byte[8192]; int n;
        while((n=in.read(b))!=-1) { if(out.size()+n>8*1024*1024) { in.close(); throw new IllegalStateException("qualification media limit exceeded"); } out.write(b,0,n); }
        in.close(); return out.toByteArray();
    }

    private void admitFixtureSecondary(long receiver, long generation, int connection,
                                       long child, byte[] config, byte[] firstFrame) {
        if (NativeBridge.nativeTestSecondaryEvent(receiver, generation, connection, child, true) ||
                !NativeBridge.nativeTestSecondaryEvent(receiver, generation, connection, child, false))
            throw new IllegalStateException("unexpected fixture setup order");
        if (NativeBridge.nativeTestProviderIngestAt(receiver, generation, config,
                packet(generation, 111, connection, firstFrame), 1L, 64, 64, child))
            throw new IllegalStateException("secondary admitted before fixture peer event");
        if (NativeBridge.nativeTestSecondaryEvent(receiver, generation + 1, connection, child, true) ||
                NativeBridge.nativeTestSecondaryEvent(receiver, generation, connection, child + 1, true) ||
                !NativeBridge.nativeTestSecondaryEvent(receiver, generation, connection, child, true))
            throw new IllegalStateException("fixture generation mismatch");
    }

    private void runIntegratedMediaCodec(Surface primary, Surface secondary, boolean qualification) throws Exception {
        if (secondaryDisplay == null || !secondaryDisplay.isValid() || primary == null || secondary == null)
            throw new IllegalStateException("distinct logical Presentation display and Surfaces required");
        int secondaryId = secondaryDisplay.getDisplayId();
        if (secondaryId == 0) throw new IllegalStateException("secondary Presentation resolved to primary display");
        record("MEDIACODEC_LOGICAL_DISPLAYS primary=0 secondary="+secondaryId+
                " primarySurface="+primary.isValid()+" secondarySurface="+secondary.isValid());

        int primaryWidth=qualification?800:32, primaryHeight=qualification?480:32;
        String profile=getIntent().getStringExtra("r7c6Profile");
        if(profile==null) profile="clarity-secondary";
        if(qualification && !"clarity-secondary".equals(profile) && !"civic-reference".equals(profile))
            throw new IllegalArgumentException("unsupported qualification profile");
        int secondaryWidth=qualification?("civic-reference".equals(profile)?584:640):64;
        int secondaryHeight=qualification?("civic-reference".equals(profile)?192:400):64;
        byte[] h110=qualification?rawAsset("qualification/primary.h264"):fixture("type110-red-32x32.h264.b64");
        byte[] h111=qualification?rawAsset("qualification/"+profile+".h264"):fixture("type111-green-64x64.h264.b64");
        record("CIVIC_QUALIFICATION_PROFILE="+(qualification?profile:"legacy-small-fixture")+
                " primary="+primaryWidth+"x"+primaryHeight+" secondary="+secondaryWidth+"x"+secondaryHeight+
                " synthetic="+qualification);
        byte[] config110 = Api17SurfaceH264Decoder.extractCodecConfig(h110);
        byte[] config111 = Api17SurfaceH264Decoder.extractCodecConfig(h111);
        Api17SurfaceH264DecoderFactory factory = new Api17SurfaceH264DecoderFactory(
                primary, primaryWidth, primaryHeight, config110, secondary, secondaryWidth, secondaryHeight, config111);
        long generation = 735010;
        long p = NativeBridge.nativeAttachSurface(primary, generation, 110, generation * 2);
        long s = NativeBridge.nativeAttachSurface(secondary, generation, 111, generation * 2 + 1);
        synchronized (integratedLifecycleLock) {
            integratedSecondaryHandle = s;
            integratedSecondaryGeneration = 1;
            integratedSecondaryRetired = false;
        }
        long receiver = 0;
        try {
            receiver = NativeBridge.nativeCreateReceiverWithMediaCodecs(generation, p, s, factory, true);
            if (receiver <= 0 || !NativeBridge.nativeTestSetupWithFormat(receiver, generation,
                    1100, primaryWidth, primaryHeight, 1101, secondaryWidth, secondaryHeight, true))
                throw new IllegalStateException("existing receiver core rejected dual MediaCodec SETUP");
            synchronized (integratedLifecycleLock) { integratedReceiver = receiver; }
            boolean duplicate = NativeBridge.nativeSetupStream(receiver, generation, 111, 1101);
            if (duplicate) throw new IllegalStateException("duplicate Type111 stream admission accepted");

            byte[][] primaryFrames = Api17SurfaceH264Decoder.extractVclFrames(h110);
            byte[][] secondaryFrames = Api17SurfaceH264Decoder.extractVclFrames(h111);
            if (NativeBridge.nativeTestProviderIdentity(receiver)!=0)
                throw new IllegalStateException("provider existed before first media submission");
            boolean formatMismatchRejected=false;
            try { formatMismatchRejected=!NativeBridge.nativeTestProviderIngestAt(receiver,generation,
                    config110,packet(generation,110,1100,primaryFrames[0]),500L,secondaryWidth,secondaryHeight,1); }
            catch(IllegalStateException expected) { formatMismatchRejected=true; }
            if (!formatMismatchRejected)
                throw new IllegalStateException("provider accepted a caller format that disagrees with receiver SETUP");
            long persistentProviderId=NativeBridge.nativeTestProviderIdentity(receiver);
            if(persistentProviderId<=0) throw new IllegalStateException("provider was not retained after first submission");
            int admittedP = 0, admittedS = 0;
            ArrayList<Long> primaryLatencyUs = new ArrayList<Long>();
            ArrayList<Long> secondaryLatencyUs = new ArrayList<Long>();
            long cpuStart = Debug.threadCpuTimeNanos();
            long runStart = SystemClock.elapsedRealtimeNanos();
            for (int i=0;i<(qualification?Math.min(6,primaryFrames.length):primaryFrames.length);i++) {
                long frameStart = SystemClock.elapsedRealtimeNanos();
                if (!NativeBridge.nativeTestProviderIngestAt(receiver, generation,
                        config110,packet(generation,110,1100,primaryFrames[i]), 1000L+i*40000L, primaryWidth, primaryHeight, 1))
                    throw new IllegalStateException("Type110 integrated access-unit ingest failed");
                primaryLatencyUs.add((SystemClock.elapsedRealtimeNanos()-frameStart)/1000L);
                admittedP++;
            }
            if(NativeBridge.nativeTestProviderIdentity(receiver)!=persistentProviderId)
                throw new IllegalStateException("provider identity changed across JNI ingress calls");
            if (!qualification) admitFixtureSecondary(receiver, generation, 1101, 1, config111, secondaryFrames[0]);
            else if (NativeBridge.nativeTestSecondaryEvent(receiver,generation,1101,1,true) ||
                    !NativeBridge.nativeTestSecondaryEvent(receiver,generation,1101,1,false) ||
                    !NativeBridge.nativeTestSecondaryEvent(receiver,generation,1101,1,true))
                throw new IllegalStateException("qualification Type111 peer event setup failed");
            for (int i=0;i<(qualification?Math.min(6,secondaryFrames.length):secondaryFrames.length);i++) {
                long frameStart = SystemClock.elapsedRealtimeNanos();
                if (!NativeBridge.nativeTestProviderIngestAt(receiver, generation,
                        config111,packet(generation,111,1101,secondaryFrames[i]), 2000L+i*40000L, secondaryWidth, secondaryHeight, 1))
                    throw new IllegalStateException("Type111 integrated access-unit ingest failed");
                secondaryLatencyUs.add((SystemClock.elapsedRealtimeNanos()-frameStart)/1000L);
                admittedS++;
            }
            long runNanos = SystemClock.elapsedRealtimeNanos()-runStart;
            long cpuNanos = Debug.threadCpuTimeNanos()-cpuStart;
            long pOut = factory.outputCount(110), sOut = factory.outputCount(111);
            record("MEDIACODEC_STREAMS type110="+primaryWidth+"x"+primaryHeight+" admitted="+admittedP+" codecInput="+
                    factory.inputCount(110)+" outputSurfaceSubmissions="+pOut);
            record("MEDIACODEC_STREAMS type111="+secondaryWidth+"x"+secondaryHeight+" admitted="+admittedS+" codecInput="+
                    factory.inputCount(111)+" outputSurfaceSubmissions="+sOut);
            record("MEDIACODEC_METRICS durationMs="+(runNanos/1000000L)+" inputFps="+
                    (((long)(admittedP+admittedS)*1000000000L)/Math.max(1L,runNanos))+
                    " cpuThreadMs="+(cpuNanos/1000000L)+" pssKb="+Debug.getPss()+
                    " type110_p50_us="+percentileUs(primaryLatencyUs,50)+" type110_p95_us="+
                    percentileUs(primaryLatencyUs,95)+" type111_p50_us="+percentileUs(secondaryLatencyUs,50)+
                    " type111_p95_us="+percentileUs(secondaryLatencyUs,95)+" outputSurfaceSubmissions="+(pOut+sOut));
            if (pOut < 1 || sOut < 1) throw new IllegalStateException("Surface output missing type110="+pOut+
                    " type111="+sOut+" inputs110="+factory.inputCount(110)+" inputs111="+factory.inputCount(111));

            if (NativeBridge.nativeTestIngestSyntheticPacketAt(receiver,generation+1,
                    packet(generation+1,110,1100,primaryFrames[0]),300000L))
                throw new IllegalStateException("stale session generation was admitted");

            byte[] malformed = new byte[]{0,0,0,1,(byte)0xff};
            if (Api17SurfaceH264Decoder.isValidAccessUnitForTest(malformed))
                throw new IllegalStateException("adapter malformed-NAL validator accepted fixture");
            boolean badAccepted = NativeBridge.nativeTestIngestSyntheticPacketAt(receiver, generation,
                    packet(generation,111,1101,malformed), 90000L);
            if (badAccepted) throw new IllegalStateException("malformed Type111 access unit accepted directValidator="+
                    Api17SurfaceH264Decoder.isValidAccessUnitForTest(malformed)+" codecInputs="+factory.inputCount(111));
            if (!NativeBridge.nativeTestIngestSyntheticPacketAt(receiver, generation,
                    packet(generation,110,1100,primaryFrames[0]), 200000L))
                throw new IllegalStateException("primary did not continue after secondary decoder failure");
            record("MEDIACODEC_SECONDARY_FAILURE_ISOLATION=PASS primary_continued=true");

            if (!NativeBridge.nativeTestSetupStreamWithFormat(receiver,generation,111,1102,secondaryWidth,secondaryHeight))
                throw new IllegalStateException("secondary re-admission after isolated failure failed");
            synchronized (integratedLifecycleLock) { integratedSecondaryGeneration = 2; }
            if(NativeBridge.nativeTestProviderIngestAt(receiver,generation,
                    config111,packet(generation,111,1101,secondaryFrames[0]),205000L,secondaryWidth,secondaryHeight,1))
                throw new IllegalStateException("retired Type111 binding accepted a delayed frame");
            if (!qualification) admitFixtureSecondary(receiver, generation, 1102, 2, config111, secondaryFrames[0]);
            else if (NativeBridge.nativeTestSecondaryEvent(receiver,generation,1102,2,true) ||
                    !NativeBridge.nativeTestSecondaryEvent(receiver,generation,1102,2,false) ||
                    !NativeBridge.nativeTestSecondaryEvent(receiver,generation,1102,2,true))
                throw new IllegalStateException("recreated qualification Type111 peer event failed");
            int restartedFrames=0;
            for(int i=0;i<(qualification?Math.min(6,secondaryFrames.length):secondaryFrames.length);i++) {
                if (!NativeBridge.nativeTestProviderIngestAt(receiver,generation,
                        config111,packet(generation,111,1102,secondaryFrames[i]),210000L+i*40000L,secondaryWidth,secondaryHeight,2))
                    throw new IllegalStateException("recreated secondary decoder failed");
                restartedFrames++;
            }
            if(NativeBridge.nativeTestProviderIdentity(receiver)!=persistentProviderId)
                throw new IllegalStateException("provider identity changed during secondary stream recreation");
            if(factory.outputCount(111)<1) throw new IllegalStateException("restarted Type111 emitted no Surface output");
            record("MEDIACODEC_SECONDARY_RESTART=PASS outputs="+factory.outputCount(111));
            int texturePixel = 0;
            int textureRed = 0, textureGreen = 0, textureBlue = 0;
            boolean greenTextureFrame = false;
            for (int attempt=0;attempt<20 && !greenTextureFrame;attempt++) {
                final CountDownLatch readbackDone = new CountDownLatch(1);
                final Bitmap[] bitmapReadback = new Bitmap[1];
                runOnUiThread(new Runnable() { public void run() {
                    TextureViewVideoOutput output = integratedTextureOutput;
                    if (output != null && output.isAvailable()) bitmapReadback[0] = output.getBitmap();
                    readbackDone.countDown();
                }});
                if (!readbackDone.await(5, TimeUnit.SECONDS))
                    throw new IllegalStateException("TextureView framework pixel readback timed out");
                if (bitmapReadback[0] != null) {
                    texturePixel = bitmapReadback[0].getPixel(bitmapReadback[0].getWidth()/2,
                            bitmapReadback[0].getHeight()/2);
                    bitmapReadback[0].recycle();
                    textureRed = Color.red(texturePixel);
                    textureGreen = Color.green(texturePixel);
                    textureBlue = Color.blue(texturePixel);
                    greenTextureFrame = textureGreen > textureRed + 20 && textureGreen > textureBlue + 20;
                }
                if (!greenTextureFrame) Thread.sleep(50);
            }
            focusedEvidence = "textureview_rgb=" + textureRed + "," + textureGreen + "," + textureBlue;
            record("TEXTUREVIEW_CONTENT_READBACK=0x" + Integer.toHexString(texturePixel) +
                    " rgb=" + textureRed + "," + textureGreen + "," + textureBlue +
                    " evidence=SurfaceTexture_content_not_window_composition_or_scanout");
            if (!greenTextureFrame)
                record("TEXTUREVIEW_VISIBLE_CONTENT=UNCONFIRMED readback=0x"+
                        Integer.toHexString(texturePixel)+" rgb="+textureRed+","+textureGreen+","+textureBlue+
                        " decoderOutputSubmissions="+factory.outputCount(111));
            // Measure the same receiver-bound provider for a bounded sustained
            // interval. The short fixture pass above proves lifecycle edges;
            // this saturated, deterministic loop gives comparable delivery and
            // Surface-submission rates over many more than six access units.
            final long soakDurationNs=TimeUnit.SECONDS.toNanos(60);
            final long soakStart=SystemClock.elapsedRealtimeNanos();
            final long soakDeadline=soakStart+soakDurationNs;
            final long soakSurface110Start=factory.outputCount(110);
            final long soakSurface111Start=factory.outputCount(111);
            int soak110=0,soak111=0,soakIndex110=0,soakIndex111=0;
            long missedPrimarySlots=0, missedSecondarySlots=0;
            ArrayList<Long> soakLatency110=new ArrayList<Long>();
            ArrayList<Long> soakLatency111=new ArrayList<Long>();
            long soakPts=400000L;
            if (qualification) {
                final long periodNs=TimeUnit.SECONDS.toNanos(1)/30L;
                long slot=0;
                while (SystemClock.elapsedRealtimeNanos()<soakDeadline) {
                    long due=soakStart+slot*periodNs;
                    long now=SystemClock.elapsedRealtimeNanos();
                    if(now<due) Thread.sleep(Math.max(1L,(due-now)/1000000L));
                    now=SystemClock.elapsedRealtimeNanos();
                    if(now-due>periodNs) { long skipped=(now-due)/periodNs; missedPrimarySlots+=skipped; missedSecondarySlots+=skipped; slot+=skipped; continue; }
                    long frameStart=SystemClock.elapsedRealtimeNanos();
                    if(!NativeBridge.nativeTestProviderIngestAt(receiver,generation,
                            config110,packet(generation,110,1100,primaryFrames[soakIndex110++%primaryFrames.length]),
                            400000L+slot*33333L,primaryWidth,primaryHeight,1))
                        throw new IllegalStateException("paced Type110 provider delivery failed");
                    soakLatency110.add((SystemClock.elapsedRealtimeNanos()-frameStart)/1000L); soak110++;
                    frameStart=SystemClock.elapsedRealtimeNanos();
                    if(!NativeBridge.nativeTestProviderIngestAt(receiver,generation,
                            config111,packet(generation,111,1102,secondaryFrames[soakIndex111++%secondaryFrames.length]),
                            400000L+slot*33333L,secondaryWidth,secondaryHeight,2))
                        throw new IllegalStateException("paced Type111 provider delivery failed");
                    soakLatency111.add((SystemClock.elapsedRealtimeNanos()-frameStart)/1000L); soak111++;
                    slot++;
                }
                missedPrimarySlots+=Math.max(0L,1800L-slot);
                missedSecondarySlots+=Math.max(0L,1800L-slot);
            } else while(SystemClock.elapsedRealtimeNanos()<soakDeadline) {
                long frameStart=SystemClock.elapsedRealtimeNanos();
                if(!NativeBridge.nativeTestProviderIngestAt(receiver,generation,
                        config110,packet(generation,110,1100,primaryFrames[soakIndex110++%primaryFrames.length]),
                        soakPts,primaryWidth,primaryHeight,1))
                    throw new IllegalStateException("sustained Type110 provider delivery failed");
                soakLatency110.add((SystemClock.elapsedRealtimeNanos()-frameStart)/1000L);
                soak110++; soakPts+=40000L;
                frameStart=SystemClock.elapsedRealtimeNanos();
                if(!NativeBridge.nativeTestProviderIngestAt(receiver,generation,
                        config111,packet(generation,111,1102,secondaryFrames[soakIndex111++%secondaryFrames.length]),
                        soakPts,secondaryWidth,secondaryHeight,2))
                    throw new IllegalStateException("sustained Type111 provider delivery failed");
                soakLatency111.add((SystemClock.elapsedRealtimeNanos()-frameStart)/1000L);
                soak111++; soakPts+=40000L;
            }
            long soakElapsed=SystemClock.elapsedRealtimeNanos()-soakStart;
            long soakOut110=factory.outputCount(110)-soakSurface110Start;
            long soakOut111=factory.outputCount(111)-soakSurface111Start;
            if(soak110<10 || soak111<10 || soakOut110<1 || soakOut111<1)
                throw new IllegalStateException("sustained provider run lacked enough inputs or Surface submissions");
            record("PROVIDER_SUSTAINED_METRICS durationMs="+(soakElapsed/1000000L)+
                    " type110AU="+soak110+" type111AU="+soak111+
                    " type110SurfaceSubmissions="+soakOut110+" type111SurfaceSubmissions="+soakOut111+
                    " aggregateAUPerSecond="+String.format(java.util.Locale.US,"%.3f",
                        ((double)(soak110+soak111))/(soakElapsed/1000000000.0))+
                    " type110_p50_us="+percentileUs(soakLatency110,50)+" type110_p95_us="+
                        percentileUs(soakLatency110,95)+" type111_p50_us="+percentileUs(soakLatency111,50)+
                    " type111_p95_us="+percentileUs(soakLatency111,95)+
                    " targetFpsPerStream="+(qualification?30:0)+
                    " type110MissedScheduleSlots="+missedPrimarySlots+" type111MissedScheduleSlots="+missedSecondarySlots+
                    " synthetic=true;Surface_submissions_are_not_scanout");
            // Withdraw while Type111 is live. The hosted Surface callback must
            // synchronously close only its provider binding and decoder before
            // the TextureView releases the borrowed Surface.
            final CountDownLatch withdrawalComplete = new CountDownLatch(1);
            final Throwable[] withdrawalFailure = new Throwable[1];
            runOnUiThread(new Runnable() { public void run() {
                try {
                    TextureViewVideoOutput output = integratedTextureOutput;
                    if (output == null) throw new IllegalStateException("integrated TextureView disappeared");
                    output.withdraw(1001);
                } catch (Throwable failure) {
                    withdrawalFailure[0] = failure;
                } finally {
                    withdrawalComplete.countDown();
                }
            }});
            if (!withdrawalComplete.await(5, TimeUnit.SECONDS))
                throw new IllegalStateException("TextureView withdrawal callback timed out");
            if (withdrawalFailure[0] != null)
                throw new IllegalStateException("TextureView withdrawal failed", withdrawalFailure[0]);
            long[] afterWithdraw = NativeBridge.nativeDebugResourceCounts();
            boolean secondaryHandleReleased;
            synchronized (integratedLifecycleLock) { secondaryHandleReleased = integratedSecondaryHandle == 0; }
            if (afterWithdraw[4] < 1 || afterWithdraw[5] < 1)
                throw new IllegalStateException("Type111 Surface withdrawal cleanup mismatch streams="+
                        afterWithdraw[4]+" decoders="+afterWithdraw[5]+" secondaryHandleReleased="+
                        secondaryHandleReleased+" providerClose="+integratedSecondaryCloseResult);
            if (integratedSecondaryCloseResult &&
                    (afterWithdraw[4] != 1 || afterWithdraw[5] != 1 || !secondaryHandleReleased))
                throw new IllegalStateException("confirmed Type111 withdrawal left resources streams="+
                        afterWithdraw[4]+" decoders="+afterWithdraw[5]+" surfaceHandleReleased="+
                        secondaryHandleReleased);
            if (integratedSecondaryCloseResult && NativeBridge.nativeTestProviderIngestAt(receiver,generation,
                    config111,packet(generation,111,1102,secondaryFrames[0]),soakPts+40000L,64,64,2))
                throw new IllegalStateException("withdrawn Type111 generation accepted a delayed access unit");
            long primaryInputsBefore = factory.inputCount(110);
            if (!NativeBridge.nativeTestProviderIngestAt(receiver,generation,
                    config110,packet(generation,110,1100,primaryFrames[0]),soakPts+80000L,32,32,1) ||
                    factory.inputCount(110) != primaryInputsBefore + 1)
                throw new IllegalStateException("Type110 continuity failed after Type111 Surface withdrawal");
            if (!integratedSecondaryCloseResult)
                throw new IllegalStateException("Type111 withdrawal remained unconfirmed after Type110 continuity; streams="+
                        afterWithdraw[4]+" decoders="+afterWithdraw[5]+" surfaceHandleReleased="+
                        secondaryHandleReleased);
            record("TYPE111_TEXTURE_WITHDRAWAL=PASS stale_frame_rejected=true primary_continued=true active_streams="+
                    afterWithdraw[4]);
            if (!NativeBridge.nativeTestProviderEnd(receiver,110,1,soakPts+120000L))
                throw new IllegalStateException("API17 Type110 decoder EOS drain failed");
            focusedEvidence="displays=0,"+secondaryId+";type110=32x32/"+admittedP+"AU/"+pOut+
                    "surfaceSubmissions;type111=64x64/"+admittedS+"AU/"+sOut+"surfaceSubmissions"+
                    ";textureviewReadback="+(greenTextureFrame?"green_fixture":"non_green")+
                    ";textureviewRGB="+textureRed+","+textureGreen+","+textureBlue+
                    ";restartFrames="+restartedFrames+";restartSurfaceSubmissions="+factory.outputCount(111)+";durationMs="+(runNanos/1000000L)+
                    ";providerSoakDurationMs="+(soakElapsed/1000000L)+";providerSoakType110AU="+soak110+
                    ";providerSoakType111AU="+soak111+";providerSoakType110SurfaceSubmissions="+soakOut110+
                    ";providerSoakType111SurfaceSubmissions="+soakOut111+";providerSoakAggregateAUperSec="+
                    String.format(java.util.Locale.US,"%.3f",((double)(soak110+soak111))/(soakElapsed/1000000000.0))+
                    ";providerSoakType110P95us="+percentileUs(soakLatency110,95)+
                    ";providerSoakType111P95us="+percentileUs(soakLatency111,95)+
                    ";withdrawProviderClose="+integratedSecondaryCloseResult+
                    ";withdrawStreams="+afterWithdraw[4]+";withdrawDecoders="+afterWithdraw[5]+
                    ";withdrawSurfaceHandleReleased="+secondaryHandleReleased+
                    ";inputMilliFps="+(((long)(admittedP+admittedS)*1000000000000L)/Math.max(1L,runNanos))+
                    ";cpuThreadMs="+(cpuNanos/1000000L)+";pssKb="+Debug.getPss()+
                    ";p50us="+percentileUs(primaryLatencyUs,50)+","+percentileUs(secondaryLatencyUs,50)+
                    ";p95us="+percentileUs(primaryLatencyUs,95)+","+percentileUs(secondaryLatencyUs,95)+
                    ";type111FailureIsolation=PASS;staleGeneration=REJECTED;EOS=PASS;cleanup=PASS";
            record("MEDIACODEC_ADAPTER_EXECUTION=PASS logicalDisplayId="+secondaryId+
                    " note=Surface_submission_is_not_scanout_readback");
        } finally {
            synchronized (integratedLifecycleLock) { integratedReceiver = 0; }
            if (receiver > 0) { NativeBridge.nativeDisconnect(receiver); NativeBridge.nativeReleaseReceiver(receiver); }
            if (p > 0) NativeBridge.nativeReleaseSurface(p);
            long ownedSecondary;
            synchronized (integratedLifecycleLock) {
                ownedSecondary = integratedSecondaryHandle;
                integratedSecondaryHandle = 0;
            }
            if (ownedSecondary > 0) NativeBridge.nativeReleaseSurface(ownedSecondary);
            requireNativeZero("integrated MediaCodec receiver cleanup");
        }
    }
    private static long percentileUs(ArrayList<Long> values,int percentile) {
        if(values.isEmpty()) return 0;
        ArrayList<Long> sorted=new ArrayList<Long>(values); Collections.sort(sorted);
        int index=(int)Math.ceil((percentile/100.0)*sorted.size())-1;
        return sorted.get(Math.max(0,Math.min(index,sorted.size()-1)));
    }
    private static byte[] packet(long generation,int type,int connection,byte[] payload) {
        byte[] out=new byte[15+payload.length];
        for(int i=0;i<8;i++) out[i]=(byte)(generation >>> (56-8*i));
        out[8]=(byte)type; out[9]=(byte)(connection>>>8); out[10]=(byte)connection;
        int n=payload.length; out[11]=(byte)(n>>>24); out[12]=(byte)(n>>>16); out[13]=(byte)(n>>>8); out[14]=(byte)n;
        System.arraycopy(payload,0,out,15,n); return out;
    }
    private void record(String line) {
        Log.i(TAG,"TRACE t="+SystemClock.elapsedRealtimeNanos()+" tid="+Thread.currentThread().getId()+
                " thread="+Thread.currentThread().getName()+" activity="+activityGeneration+
                " case="+activeTestCase+" event="+line);
    }
    private void saveResult(int cycles,String error) {
        String result=(error==null?"RESULT=PASS":"RESULT=FAIL")+"\nCYCLES="+cycles+"\nERROR="+(error==null?"NONE":error)+"\nRUNTIME="+System.getProperty("java.vm.name")+"\nAPI="+android.os.Build.VERSION.SDK_INT+"\nEVIDENCE="+focusedEvidence+"\nPRIMARY_SURFACE="+primarySurfaceGeometry+"\n";
        try { FileOutputStream out=openFileOutput("r7c2-result.txt",MODE_PRIVATE); out.write(result.getBytes("UTF-8")); out.close(); }
        catch(Exception e) { Log.e(TAG,"result write failed",e); }
        Log.i(TAG,result);
    }
    protected void onPause() { record("ACTIVITY_PAUSED"); super.onPause(); }
    protected void onStop() { record("ACTIVITY_STOPPED"); super.onStop(); }
    protected void onResume() { super.onResume(); record("ACTIVITY_RESUMED"); }
    protected void onDestroy() {
        record("ACTIVITY_DESTROY_BEGIN");
        try {
            // Receiver disconnect below owns the read-side shutdown. Calling
            // the explicit diagnostic socket hook here would race its own
            // scoped test operation and is not part of Activity cleanup.
            record("RACE_CONTROLLER_STATE phase=onDestroy idle="+R7C6TestBridge.raceControllerIdle());
            if(activeSocketRace) {
                record("SOCKET_CLOSE_BEGIN");
                try { R7C6TestBridge.shutdownActiveSocket(); }
                catch(Throwable t) { record("SOCKET_CLOSE_ERROR="+t.getClass().getName()); }
                record("SOCKET_CLOSE_END");
            }
            record("NATIVE_SHUTDOWN_BEGIN");
            if(secondaryHost!=null) { record("PRESENTATION_DISMISS_REQUESTED"); secondaryHost.close(); record("PRESENTATION_DISMISSED"); }
            long secondary=activeRaceSecondarySurface; activeRaceSecondarySurface=0;
            long primary=activeRacePrimarySurface; activeRacePrimarySurface=0;
            if(secondary>0) NativeBridge.nativeReleaseSurface(secondary);
            if(primary>0) NativeBridge.nativeReleaseSurface(primary);
            long receiver=activeRaceReceiver; activeRaceReceiver=0;
            if(receiver>0) { NativeBridge.nativeDisconnect(receiver); NativeBridge.nativeReleaseReceiver(receiver); }
            if(activityDestroyAudio!=null) { activityDestroyAudio.close(); activityDestroyAudio=null; }
            activityDestroyInput=null;
            requireNativeZero("Activity onDestroy cleanup");
            record("NATIVE_SHUTDOWN_END");
            record("ACTIVITY_DESTROY_PROJECT_OWNERS_RELEASED");
        } catch(Throwable t) { record("ACTIVITY_DESTROY_CLEANUP_ERROR="+t.getClass().getName()); }
        finally { super.onDestroy(); record("ACTIVITY_DESTROYED"); activityDestroyed.countDown(); }
    }
}
