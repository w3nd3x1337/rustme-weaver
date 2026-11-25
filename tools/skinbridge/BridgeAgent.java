package weaver.bridge;
import java.lang.instrument.Instrumentation;
import java.lang.reflect.*;
import java.nio.file.*;
import java.nio.charset.StandardCharsets;
import java.util.*;

/** Read-only first stage. No class transformers, attach calls or game mutations. */
public final class BridgeAgent {
  private static volatile Instrumentation instrumentation;
  private static Path output;
  private static final Set<String> TARGETS=Set.of(
    "rustme.5239366893720", "rustme.2711205798902",
    "rustme.68056245879075", "rustme.91475539903",
    "rustme.444766766648", "rustme.5988624199330",
    "rustme.39513795596", "weaver.bridge.BridgeAgent");
  public static void premain(String args, Instrumentation inst) {
    instrumentation=inst;
    output=Paths.get(args==null||args.isEmpty()?"weaver-bridge":args).toAbsolutePath().normalize();
    try { Files.createDirectories(output); write("agent-status.json","{\"phase\":\"started\",\"readOnly\":true}"); }
    catch(Exception e){return;}
    Thread worker=new Thread(()->{
      int last=-1;
      for(int attempts=0;attempts<240;attempts++) {
        try {
          var loaded=instrumentation.getAllLoadedClasses();
          var selected=new ArrayList<Class<?>>();
          for(var type:loaded) if(TARGETS.contains(type.getName()))selected.add(type);
          if(selected.size()!=last){describe(selected,loaded.length);last=selected.size();}
          Thread.sleep(1000);
        } catch(Throwable e) {
          try { write("agent-status.json","{\"phase\":\"failed\",\"readOnly\":true,\"error\":"+quote(e.toString())+"}"); }catch(Exception ignored){}
          return;
        }
      }
    },"Weaver model metadata");
    worker.setDaemon(true);worker.start();
  }
  static String quote(String input){return "\""+input.replace("\\","\\\\").replace("\"","\\\"").replace("\n","\\n").replace("\r","\\r").replace("\t","\\t")+"\"";}
  static void write(String file,String contents)throws Exception {
    var temporary=output.resolve(file+".pending");var target=output.resolve(file);
    Files.writeString(temporary,contents,StandardCharsets.UTF_8);
    try{Files.move(temporary,target,StandardCopyOption.REPLACE_EXISTING,StandardCopyOption.ATOMIC_MOVE);}
    catch(AtomicMoveNotSupportedException e){Files.move(temporary,target,StandardCopyOption.REPLACE_EXISTING);}
  }
  static void describe(List<Class<?>> classes,int total)throws Exception {
    StringBuilder result=new StringBuilder("{\"readOnly\":true,\"loadedClasses\":"+total+",\"classes\":[");boolean first=true;
    for(var type:classes){
      if(!first)result.append(',');first=false;
      result.append("{\"name\":").append(quote(type.getName())).append(",\"fields\":[");boolean initial=true;
      try {
        for(var f:type.getDeclaredFields()){
          if(!initial)result.append(',');initial=false;
          result.append("{\"name\":").append(quote(f.getName())).append(",\"type\":").append(quote(f.getType().getName())).append(",\"modifiers\":").append(f.getModifiers()).append('}');
        }
      }catch(Throwable e){result.append("{\"error\":").append(quote(e.toString())).append('}');}
      result.append("],\"methods\":[");initial=true;
      try {
        for(var method:type.getDeclaredMethods()){
          if(!initial)result.append(',');initial=false;
          result.append("{\"name\":").append(quote(method.getName())).append(",\"returnType\":").append(quote(method.getReturnType().getName())).append(",\"modifiers\":").append(method.getModifiers()).append(",\"parameters\":[");boolean p=true;
          for(var parameter:method.getParameterTypes()){if(!p)result.append(',');p=false;result.append(quote(parameter.getName()));}
          result.append("]}");
        }
      }catch(Throwable e){result.append("{\"error\":").append(quote(e.toString())).append('}');}
      result.append("]}");
    }
    result.append("]}");write("model-metadata.json",result.toString());
    write("agent-status.json","{\"phase\":\"metadata\",\"readOnly\":true,\"matchedClasses\":"+classes.size()+",\"loadedClasses\":"+total+"}");
  }
  public static void main(String[] args)throws Exception {
    if(instrumentation==null)throw new IllegalStateException("Agent did not start");
    Thread.sleep(1500);
    var metadata=Files.readString(output.resolve("model-metadata.json"));
    if(!metadata.contains("weaver.bridge.BridgeAgent"))throw new IllegalStateException("Agent class not found");
    System.out.println("PASS: startup instrumentation, loaded-class lookup and read-only reflection");
  }
}
