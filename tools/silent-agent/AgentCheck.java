import java.lang.instrument.Instrumentation;
public class AgentCheck {
 public static void premain(String args, Instrumentation inst) {
  System.out.println("INSTRUMENTATION_OK retransform="+inst.isRetransformClassesSupported());
 }
}
