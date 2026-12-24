import com.google.gson.JsonElement;
import com.google.gson.JsonObject;
import com.google.gson.JsonParser;
import net.jpountz.lz4.LZ4Factory;
import net.jpountz.lz4.LZ4FrameInputStream;
import net.jpountz.xxhash.XXHashFactory;
import org.brotli.dec.BrotliInputStream;
import java.io.*;
import java.nio.charset.StandardCharsets;
import java.nio.file.*;
import java.util.Locale;
import java.util.Map;
import java.util.zip.*;

/** 将额外的只读格式转换为内部临时归档，绝不直接向目标文件夹展开。 */
public final class FengRead {
    private final ZipOutputStream output;
    private final long budget;
    private long written;
    private final byte[] buffer = new byte[131072];

    private FengRead(ZipOutputStream output, long budget) {
        this.output = output;
        this.budget = budget;
    }
    private void append(byte[] data, int count) throws IOException {
        if (count > budget - written) throw new IOException("Temporary disk limit reached");
        output.write(data, 0, count);
        written += count;
    }
    private static String safe(String name) throws IOException {
        if (name.isEmpty() || name.length()>255 || name.equals(".") || name.equals("..")
                || name.contains("\\") || name.contains("/") || name.contains(":") || name.contains("\0")) {
            throw new IOException("Invalid archive member");
        }
        return name;
    }
    private void fromAsar(RandomAccessFile file, long base, JsonObject entries, String prefix, int depth) throws IOException {
        if (depth > 100) throw new IOException("Directory nesting limit");
        for (Map.Entry<String,JsonElement> row : entries.entrySet()) {
            String path = prefix + safe(row.getKey());
            JsonObject entry = row.getValue().getAsJsonObject();
            if (entry.has("link") || (entry.has("unpacked") && entry.get("unpacked").getAsBoolean())) {
                throw new IOException("External ASAR files and symbolic links are not supported");
            }
            boolean dir = entry.has("files");
            output.putNextEntry(new ZipEntry(path+(dir ? "/" : "")));
            if (dir) {
                output.closeEntry();
                fromAsar(file, base, entry.getAsJsonObject("files"),path+"/",depth+1);
            } else {
                long size=entry.get("size").getAsLong();
                long off=entry.has("offset")?entry.get("offset").getAsLong():0;
                if (off<0 || size<0 || off>file.length()-base || size>file.length()-base-off) {
                    throw new IOException("Invalid ASAR range");
                }
                file.seek(base+off);
                while (size>0) {
                    int n=(int)Math.min(size,buffer.length);
                    file.readFully(buffer,0,n);
                    append(buffer,n);
                    size-=n;
                }
                output.closeEntry();
            }
        }
    }
    private void readAsar(Path input) throws IOException {
        try(RandomAccessFile file=new RandomAccessFile(input.toFile(),"r")){
            int prefix=Integer.reverseBytes(file.readInt());
            int bytes=Integer.reverseBytes(file.readInt());
            int inner=Integer.reverseBytes(file.readInt());
            int length=Integer.reverseBytes(file.readInt());
            if(prefix!=4 || length<2 || length>32*1024*1024 || bytes<length+8 || inner!=bytes-4 || bytes>file.length()-8) {
                throw new IOException("Invalid ASAR header");
            }
            byte[] json=new byte[length];
            file.readFully(json);
            JsonObject root=JsonParser.parseString(new String(json,StandardCharsets.UTF_8)).getAsJsonObject();
            fromAsar(file,8L+bytes,root.getAsJsonObject("files"),"",0);
        }
    }
    private static int digit(char c,boolean xx) throws IOException {
        int value=xx?"+-0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz".indexOf(c):
                (c>=32&&c<=96?(c-32)&63:-1);
        if(value<0)throw new IOException("Invalid encoded data");
        return value;
    }
    private void decode(Path file,boolean xx) throws IOException {
        try (BufferedReader reader=Files.newBufferedReader(file,StandardCharsets.ISO_8859_1)) {
            String line;
            boolean found=false;
            while((line=reader.readLine())!=null) {
                if (!line.matches("begin [0-7]{3,4} .+")) continue;
                found=true;
                output.putNextEntry(new ZipEntry(safe(line.split(" ",3)[2])));
                boolean complete=false;
                while((line=reader.readLine())!=null) {
                    if (line.equals("end")) {complete=true;break;}
                    if (line.isEmpty()) continue;
                    int size=digit(line.charAt(0),xx),bits=0,acc=0,n=0;
                    for(int i=1;i<line.length()&&n<size;i++) {
                        acc=(acc<<6)|digit(line.charAt(i),xx);bits+=6;
                        if(bits>=8){bits-=8;buffer[n++]=(byte)(acc>>>bits);}
                    }
                    if(n!=size)throw new IOException("Truncated encoded line");
                    append(buffer,n);
                }
                if(!complete)throw new IOException("Missing end marker");
                output.closeEntry();
            }
            if (!found) throw new IOException("No encoded data");
        }
    }
    private void convert(Path input) throws IOException {
        String name=input.getFileName().toString();
        String ext=name.substring(name.lastIndexOf('.')+1).toLowerCase(Locale.ROOT);
        switch(ext){
            case "asar":readAsar(input);break;
            case "uu":case "uue":case "xxe":decode(input,ext.equals("xxe"));break;
            case "br": case "lz4":
                try(InputStream in=new BufferedInputStream(Files.newInputStream(input));
                    InputStream stream=ext.equals("br")?new BrotliInputStream(in):
                        new LZ4FrameInputStream(in,LZ4Factory.safeInstance().safeDecompressor(),XXHashFactory.safeInstance().hash32())) {
                    output.putNextEntry(new ZipEntry(safe(name.substring(0,name.lastIndexOf('.')))));
                    int n;
                    while((n=stream.read(buffer))>=0)append(buffer,n);
                    output.closeEntry();
                }
                break;
            default:throw new IOException("Unsupported format");
        }
    }
    public static void main(String[] args) throws IOException {
        Path dest=Paths.get(args[1]);
        long limit=Math.min(32L<<30,Files.getFileStore(dest.getParent()).getUsableSpace()-(512L<<20));
        try(ZipOutputStream out=new ZipOutputStream(new BufferedOutputStream(Files.newOutputStream(dest,StandardOpenOption.CREATE_NEW)))) {
            out.setLevel(0);
            new FengRead(out,limit).convert(Paths.get(args[0]));
        }
    }
}
