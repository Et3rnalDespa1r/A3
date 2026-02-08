import pandas as pd
import matplotlib.pyplot as plt

df = pd.read_csv('hll_improved.csv')

plt.figure(figsize=(10, 6))

plt.plot(df['Step'], df['TrueCount'], 'k--', label='Истинное значение', linewidth=2)
plt.plot(df['Step'], df['Est_Standard'], 'b-', label='Standard HLL (8 bit)', alpha=0.7)
plt.plot(df['Step'], df['Est_Compact'], 'r:', label='Compact HLL (5 bit)', linewidth=3)

plt.title('Сравнение точности: Standard vs Memory-Optimized HLL')
plt.xlabel('Количество элементов')
plt.ylabel('Оценка кардинальности')
plt.legend()
plt.grid(True)

plt.tight_layout()
plt.savefig('graph_3_optimization.png')
plt.show()

print("График сохранен как graph_3_optimization.png")