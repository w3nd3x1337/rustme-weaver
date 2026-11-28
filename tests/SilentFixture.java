import sun.misc.Unsafe;
import java.lang.reflect.Field;

public final class SilentFixture {
    public static final class Packet { public float yaw=3, pitch=4; }
    public static final class Constructed {
        final long revision,stream,sequence,cadence,nanos;
        final float yaw,pitch,fraction;final int moveSequence;final double renderTick;
        public Constructed(long revision,long stream,long sequence,long cadence,long nanos,float yaw,float pitch,int moveSequence,float fraction,double renderTick){
            this.revision=revision;this.stream=stream;this.sequence=sequence;this.cadence=cadence;this.nanos=nanos;
            this.yaw=yaw;this.pitch=pitch;this.moveSequence=moveSequence;this.fraction=fraction;this.renderTick=renderTick;
        }
    }
    public static final class Profile {
        final long revision;final float recoil;
        public Profile(long revision,String weapon,String uuid,Object mode,long rpm,int pellets,long burst,long interval,boolean continuous,float inaccurate,Object curve,float a,float b,float c,float d,float e,float f,float g,float h,float i,float j,int k,int l,int m,float n,float o,float p,float q,long windup){
            if(!weapon.equals("test")||!uuid.equals("uuid")||mode!=encoder||curve!=descriptor||rpm!=22||pellets!=3||burst!=44||interval!=55||!continuous||inaccurate!=.5f||q!=17||windup!=88)throw new AssertionError("Profile arguments changed");
            this.revision=revision;this.recoil=a;
        }
        public Profile(int seen,long revision,String weapon,String uuid,Object mode,long rpm,int pellets,long burst,long interval,boolean continuous,float inaccurate,Object curve,float a,float b,float c,float d,float e,float f,float g,float h,float i,float j,int k,int l,int m,float n,float o,float p,float q,long windup,Object marker){
            this(revision,weapon,uuid,mode,rpm,pellets,burst,interval,continuous,inaccurate,curve,a,b,c,d,e,f,g,h,i,j,k,l,m,n,o,p,q,windup);
            if(seen!=1234||marker!=encoder)throw new AssertionError("Incoming profile mask/marker changed");
        }
    }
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
    public static boolean runConstructor(int rounds) {
        for(int i=0;i<rounds;i++){
            Constructed p=new Constructed(11,22,33,44,55,3,4,66,.5f,77.25);
            if(p.yaw!=42||p.pitch!=-13||p.revision!=11||p.stream!=22||p.sequence!=33||p.cadence!=44||p.nanos!=55||p.moveSequence!=66||p.fraction!=.5f||p.renderTick!=77.25||cameraYaw!=7||cameraPitch!=8)return false;
            if(i%10000==0)System.gc();
        }
        return true;
    }
    public static boolean constructorUnhooked(){Constructed p=new Constructed(11,22,33,44,55,3,4,66,.5f,77.25);return p.yaw==3&&p.pitch==4;}
    public static boolean runProfiles(int rounds){
        for(int i=0;i<rounds;i++){
            Profile p=new Profile(11,"test","uuid",encoder,22,3,44,55,true,.5f,descriptor,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,88);
            if(p.revision!=11||p.recoil!=1)return false;
            if(i%10000==0)System.gc();
        }
        return true;
    }
    public static boolean runIncomingProfiles(int rounds){
        for(int i=0;i<rounds;i++){
            Profile p=new Profile(1234,11,"test","uuid",encoder,22,3,44,55,true,.5f,descriptor,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,88,encoder);
            if(p.revision!=11||p.recoil!=1)return false;
            if(i%10000==0)System.gc();
        }
        return true;
    }
}
