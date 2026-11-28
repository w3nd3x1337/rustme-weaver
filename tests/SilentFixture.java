import sun.misc.Unsafe;
import java.lang.reflect.Field;

public final class SilentFixture {
    public static final class Packet { public float yaw=3, pitch=4; }
    static final Object encoder=new Object(),descriptor=new Object();
    static volatile float sink;
    static float cameraYaw=7,cameraPitch=8;
    static int count;
    public static void serialize(Packet packet,Object encoder,Object descriptor) {
        if(encoder!=SilentFixture.encoder||descriptor!=SilentFixture.descriptor)throw new AssertionError("Corrupted encoder arguments");
        sink=packet.yaw+packet.pitch;count++;
    }
    static Unsafe unsafe() throws Exception {
        Field f=Unsafe.class.getDeclaredField("theUnsafe");f.setAccessible(true);return (Unsafe)f.get(null);
    }
    public static long yawOffset() throws Exception {return unsafe().objectFieldOffset(Packet.class.getField("yaw"));}
    public static long pitchOffset() throws Exception {return unsafe().objectFieldOffset(Packet.class.getField("pitch"));}
    public static boolean run(int rounds) {
        count=0;
        for(int i=0;i<rounds;i++){
            Packet packet=new Packet();serialize(packet,encoder,descriptor);
            if(packet.yaw!=42||packet.pitch!=-13||sink!=29||cameraYaw!=7||cameraPitch!=8)return false;
            if(i%10000==0)System.gc();
        }
        return count==rounds;
    }
    public static boolean unhooked() {Packet p=new Packet();serialize(p,encoder,descriptor);return p.yaw==3&&p.pitch==4&&sink==7;}
}
