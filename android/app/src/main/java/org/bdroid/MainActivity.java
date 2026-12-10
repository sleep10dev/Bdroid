package org.bdroid;

import android.content.res.AssetManager;
import android.util.Log;

import org.libsdl.app.SDLActivity;

import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.util.zip.ZipEntry;
import java.util.zip.ZipInputStream;

/**
 * Activity principal do Bdroid.
 *
 * Estende SDLActivity: toda a inicialização do SDL2 (superfície, entrada,
 * ciclo de vida) fica na classe do SDL; o código C++ entra pela função
 * SDL_main em app/src/main/cpp/main.cpp.
 *
 * A biblioteca nativa principal precisa se chamar "main" (libmain.so),
 * porque é o que a SDLActivity carrega por padrão depois de "SDL2".
 *
 * Além disso, extrai a biblioteca padrão do Python dos assets na primeira
 * execução (ver docs/PYTHON.md). O C++ procura essa pasta pelo caminho
 * interno do app, em `files/python313`.
 */
public class MainActivity extends SDLActivity {

    private static final String TAG = "Bdroid";
    private static final String PY_ASSET = "python313.zip";
    private static final String PY_DIR = "python313";
    private static final String PY_MARK = ".ok";

    @Override
    protected String[] getLibraries() {
        return new String[] {
            "SDL2",
            "main"
        };
    }

    @Override
    protected void onCreate(android.os.Bundle savedInstanceState) {
        extractPython();
        super.onCreate(savedInstanceState);
    }

    /**
     * Descompacta `assets/python313.zip` em `files/python313` uma única vez.
     *
     * O zip tem duas árvores (uma por ABI) além da biblioteca padrão; só as
     * entradas da ABI do aparelho e as compartilhadas são gravadas.
     */
    private void extractPython() {
        final File target = new File(getFilesDir(), PY_DIR);
        final File mark = new File(target, PY_MARK);
        if (mark.exists()) {
            return;
        }

        final AssetManager assets = getAssets();
        try (InputStream raw = assets.open(PY_ASSET)) {
            final String abi = android.os.Build.SUPPORTED_ABIS[0];
            final byte[] buffer = new byte[64 * 1024];
            int files = 0;

            try (ZipInputStream zip = new ZipInputStream(raw)) {
                ZipEntry entry;
                while ((entry = zip.getNextEntry()) != null) {
                    final String name = entry.getName();
                    if (entry.isDirectory() || !keepEntry(name, abi)) {
                        zip.closeEntry();
                        continue;
                    }

                    /* As extensões vêm em <abi>/...: na extração elas vão
                     * para lib-dynload/, que é o que o C++ põe no sys.path. */
                    final String outName = name.startsWith(abi + "/")
                            ? "lib-dynload/" + name.substring(abi.length() + 1)
                            : name;
                    final File out = new File(target, outName);
                    final File parent = out.getParentFile();
                    if (parent != null && !parent.exists() && !parent.mkdirs()) {
                        Log.w(TAG, "nao criei " + parent);
                        continue;
                    }
                    try (FileOutputStream stream = new FileOutputStream(out)) {
                        int read;
                        while ((read = zip.read(buffer)) > 0) {
                            stream.write(buffer, 0, read);
                        }
                    }
                    files++;
                    zip.closeEntry();
                }
            }

            if (!target.exists() && !target.mkdirs()) {
                Log.w(TAG, "nao criei " + target);
            }
            try (FileOutputStream ok = new FileOutputStream(mark)) {
                ok.write(("python: " + files + " arquivos\n").getBytes("UTF-8"));
            }
            Log.i(TAG, "biblioteca padrao do Python extraida (" + files + " arquivos)");
        }
        catch (IOException error) {
            Log.w(TAG, "Python indisponivel: " + error.getMessage());
        }
    }

    /** Fica com as entradas compartilhadas e as da ABI atual. */
    private static boolean keepEntry(String name, String abi) {
        final int slash = name.indexOf('/');
        if (slash < 0) {
            return true;
        }
        final String first = name.substring(0, slash);
        if (first.equals("arm64-v8a") || first.equals("x86_64")
                || first.equals("armeabi-v7a") || first.equals("x86")) {
            return first.equals(abi);
        }
        return true;
    }
}
