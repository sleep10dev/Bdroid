package org.bdroid;

import org.libsdl.app.SDLActivity;

/**
 * Activity principal do Bdroid.
 *
 * Estende SDLActivity: toda a inicialização do SDL2 (superfície, entrada,
 * ciclo de vida) fica na classe do SDL; o código C++ entra pela função
 * SDL_main em app/src/main/cpp/main.cpp.
 *
 * A biblioteca nativa principal precisa se chamar "main" (libmain.so),
 * porque é o que a SDLActivity carrega por padrão depois de "SDL2".
 */
public class MainActivity extends SDLActivity {

    @Override
    protected String[] getLibraries() {
        return new String[] {
            "SDL2",
            "main"
        };
    }
}
