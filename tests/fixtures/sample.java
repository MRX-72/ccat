// Java sample
import java.util.ArrayList;
import java.util.List;

public class Main {
    private static final int LIMIT = 10;

    public static void main(String[] args) {
        List<String> names = new ArrayList<>();
        names.add("ada");
        for (int i = 0; i < LIMIT; i++) {
            if (i % 2 == 0) {
                System.out.println("even: " + i);
            }
        }
        System.out.println(names);
    }
}
