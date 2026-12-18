// Read-only audit of jmcs for ClarityLink: callers of libc I/O, crypto
// functions and functions using protocol strings; decompiles the relevant ones.
// @category ClarityLink
import ghidra.app.decompiler.DecompInterface;
import ghidra.app.decompiler.DecompileResults;
import ghidra.app.script.GhidraScript;
import ghidra.program.model.address.Address;
import ghidra.program.model.listing.Data;
import ghidra.program.model.listing.DataIterator;
import ghidra.program.model.listing.Function;
import ghidra.program.model.symbol.Reference;
import ghidra.program.model.symbol.Symbol;
import java.io.File;
import java.io.PrintWriter;
import java.util.LinkedHashSet;
import java.util.Set;
import java.util.TreeSet;

public class ClarityLinkAudit extends GhidraScript {
    private static final String[] IO = {"read", "write", "writev", "recv", "recvfrom", "recvmsg", "send", "sendto", "accept", "close"};
    private static final String[] CRYPTO = {"AirPlay_DeriveAESKeySHA512ForScreen", "AES_CTR_Init", "AES_CTR_Update"};
    private static final String[] STRINGS = {"timingPort", "eventPort", "dataPort", "/command", "streamConnectionID"};

    private Set<Function> callersOf(Function f) {
        Set<Function> out = new LinkedHashSet<>();
        if (f == null) return out;
        Set<Address> targets = new LinkedHashSet<>();
        targets.add(f.getEntryPoint());
        Address[] thunks = f.getFunctionThunkAddresses(true);
        if (thunks != null) for (Address a : thunks) targets.add(a);
        for (Address a : targets) {
            for (Reference r : getReferencesTo(a)) {
                Function c = getFunctionContaining(r.getFromAddress());
                if (c != null) out.add(c);
            }
        }
        return out;
    }

    private Function byName(String name) {
        for (Function f : currentProgram.getFunctionManager().getFunctions(true)) {
            if (f.getName().equals(name)) return f;
        }
        for (Function f : currentProgram.getFunctionManager().getExternalFunctions()) {
            if (f.getName().equals(name)) return f;
        }
        return null;
    }

    @Override
    public void run() throws Exception {
        String outDir = getScriptArgs().length > 0 ? getScriptArgs()[0] : "/tmp";
        PrintWriter rep = new PrintWriter(new File(outDir, "audit.txt"), "UTF-8");
        Set<Function> toDecompile = new LinkedHashSet<>();

        rep.println("== libc I/O callers");
        for (String n : IO) {
            Set<String> names = new TreeSet<>();
            for (Function c : callersOf(byName(n))) names.add(c.getName());
            rep.println(n + " (" + names.size() + "): " + names);
        }
        rep.println("\n== crypto callers");
        for (String n : CRYPTO) {
            Function f = byName(n);
            rep.println(n + " @ " + (f == null ? "missing" : f.getEntryPoint()));
            for (Function c : callersOf(f)) {
                rep.println("   <- " + c.getName() + " @ " + c.getEntryPoint());
                toDecompile.add(c);
            }
            if (f != null) toDecompile.add(f);
        }
        rep.println("\n== string users");
        DataIterator it = currentProgram.getListing().getDefinedData(true);
        while (it.hasNext() && !monitor.isCancelled()) {
            Data d = it.next();
            Object v = d.getValue();
            if (!(v instanceof String)) continue;
            String s = (String) v;
            for (String want : STRINGS) {
                if (!s.equals(want) && !s.startsWith(want + " ") && !s.equals("/" + want)) continue;
                for (Reference r : getReferencesTo(d.getAddress())) {
                    Function c = getFunctionContaining(r.getFromAddress());
                    rep.println("\"" + s + "\" @ " + d.getAddress() + " <- " + (c == null ? r.getFromAddress() : c.getName()));
                    if (c != null) toDecompile.add(c);
                }
            }
        }
        rep.close();

        DecompInterface dec = new DecompInterface();
        dec.openProgram(currentProgram);
        PrintWriter out = new PrintWriter(new File(outDir, "decompiled.c"), "UTF-8");
        for (Function f : toDecompile) {
            if (f.isExternal() || f.isThunk()) continue;
            DecompileResults res = dec.decompileFunction(f, 120, monitor);
            out.println("// ===== " + f.getName() + " @ " + f.getEntryPoint());
            out.println(res.decompileCompleted() ? res.getDecompiledFunction().getC() : "// decompile failed: " + res.getErrorMessage());
        }
        out.close();
        dec.dispose();
        println("audit written to " + outDir);
    }
}
