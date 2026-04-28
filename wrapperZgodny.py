import subprocess
import os
import re

class FPGrowthWrapper:
    def __init__(self, cpp_source="regulyAsocjacyjneZgodne.cpp", executable_name="gr"):
        self.cpp_source = cpp_source
        self.executable = f"./{executable_name}"
        if os.name == 'nt':  # Obsługa Windows
            self.executable += ".exe"

    def compile_cpp(self):
        """Kompiluje program C++"""
        try:
            subprocess.run(["g++", "-std=c++17", self.cpp_source, "-o", self.executable], check=True)
            return True
        except subprocess.CalledProcessError:
            print("Błąd kompilacji! Upewnij się, że g++ jest dostępny.")
            return False

    def solve(self, min_support, min_confidence, verbose=False):
        """
        Kompiluje i wywołuje program C++ z trzema parametrami.
        Zwraca listę reguł jako słowniki.
        """
        if not os.path.exists(self.executable):
            if not self.compile_cpp():
                return None

        # Mapowanie boolean verbose na string "1" lub "0" dla C++
        v_param = "1" if verbose else "0"

        try:
            result = subprocess.run(
                [self.executable, str(min_support), str(min_confidence), v_param],
                capture_output=True,
                text=True,
                encoding='utf-8'
            )

            if result.returncode != 0:
                print(f"Błąd wykonania: {result.stderr}")
                return []

            # Przetwarzanie tekstu z C++ na listę słowników
            return self._parse_output(result.stdout)

        except Exception as e:
            print(f"Wystąpił błąd: {str(e)}")
            return []

    def _parse_output(self, raw_output):
        """
        Parsuje wyjście tekstowe z C++ do formatu:
        { 'A': List, 'B': List, 'supp': number, 'conf': number }
        """
        rules = []
        # Regex szukający wzorca: { A B } => { C }, support = s, confidence = c
        pattern = r"\{(.*)\}\s*=>\s*\{(.*)\},\s*support\s*=\s*([\d\.]+),\s*confidence\s*=\s*([\d\.]+)"
        
        matches = re.finditer(pattern, raw_output)
        
        for match in matches:
            lhs_str = match.group(1).strip()
            rhs_str = match.group(2).strip()
            
            rule = {
                'A': lhs_str.split(),  # Rozbija string na listę po spacjach
                'B': rhs_str.split(),
                'supp': float(match.group(3)),
                'conf': float(match.group(4))
            }
            rules.append(rule)
            
        return rules

if __name__ == "__main__":
    wrapper = FPGrowthWrapper(cpp_source="plik.cpp")
    
    # Wywołanie solve
    wyniki = wrapper.solve(min_support=1000, min_confidence=0.5, verbose=False)

    for r in wyniki:
        print(f"Reguła: {r['A']} -> {r['B']} (S: {r['supp']}, C: {r['conf']})")