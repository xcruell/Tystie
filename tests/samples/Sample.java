package sample;

import java.util.List;

/** Documentation, see {@link List}. */
public final class Sample implements Runnable {
    private static final int LIMIT = 1_000;

    @Override
    public void run() {
        String text = """
            A block of "text"
            """;
        for (String word : List.of("a", "b")) {
            System.out.println(word + 'c' + LIMIT); // print
        }
    }
}
