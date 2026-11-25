import com.sun.tools.attach.VirtualMachine;
class AttachCheck {
 public static void main(String[] args) throws Exception {
  var vm=VirtualMachine.attach(args[0]);
  try { System.out.println("Attach OK: "+vm.getSystemProperties().getProperty("java.vm.version")); }
  finally { vm.detach(); }
 }
}
