import com.orangesignal.jlha.LhaHeader;
import com.orangesignal.jlha.LhaOutputStream;
import java.io.*;
import java.nio.charset.Charset;
import java.nio.file.*;
import java.nio.file.attribute.BasicFileAttributes;
import java.util.Date;
import java.util.Properties;

/** 只负责写出传统 LHA。源文件清单由主程序限定在所选目录。 */
public final class FengLha {
    private FengLha() {}

    public static void main(String[] args) throws IOException {
        Path target = Paths.get(args[0]);
        Path scratch = target.resolveSibling("compression.tmp");
        Path base = Paths.get("").toAbsolutePath();
        Properties options = new Properties();
        Charset encoding = Charset.forName(args[1]);
        options.setProperty("lha.encoding", encoding.name());
        try (RandomAccessFile temp = new RandomAccessFile(scratch.toFile(), "rw");
             OutputStream output = new BufferedOutputStream(Files.newOutputStream(target, StandardOpenOption.CREATE_NEW));
             LhaOutputStream archive = new LhaOutputStream(output, temp, options)) {
            SimpleFileVisitor<Path> writer = new SimpleFileVisitor<Path>() {
                private void append(Path path, BasicFileAttributes attrs, boolean folder) throws IOException {
                    String name = base.relativize(path).toString() + (folder ? File.separator : "");
                    if (!encoding.newEncoder().canEncode(name) || (!folder && attrs.size() >= 0xFFFFFFFFL)) {
                        throw new IOException("LHA name or size unsupported, use ZIP or 7Z.");
                    }
                    LhaHeader entry = new LhaHeader(name, new Date(attrs.lastModifiedTime().toMillis()));
                    entry.setHeaderLevel(2);
                    entry.setCompressMethod(folder ? "-lhd-" : "-lh7-");
                    archive.putNextEntry(entry);
                    if (!folder) {
                        Files.copy(path, archive);
                    }
                    archive.closeEntry();
                }
                @Override public FileVisitResult preVisitDirectory(Path path, BasicFileAttributes attrs) throws IOException {
                    if (attrs.isOther() || attrs.isSymbolicLink()) throw new IOException("Link unsupported");
                    append(path, attrs, true);
                    return FileVisitResult.CONTINUE;
                }
                @Override public FileVisitResult visitFile(Path path, BasicFileAttributes attrs) throws IOException {
                    if (!attrs.isRegularFile()) throw new IOException("Link unsupported");
                    append(path, attrs, false);
                    return FileVisitResult.CONTINUE;
                }
            };
            for (int i = 2; i < args.length; i++) {
                Path input = Paths.get(args[i]).toAbsolutePath().normalize();
                if (!base.equals(input.getParent())) throw new IOException("Invalid source");
                Files.walkFileTree(input, writer);
            }
        } finally {
            Files.deleteIfExists(scratch);
        }
    }
}
