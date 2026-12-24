#pragma once
#include <cstdint>
#include <atomic>
#include <memory>
#include <vector>

namespace junco {
// Una sola cola es dueña del cursor y de la memoria de una instancia.
// Cada lectura devuelve PCM estéreo intercalado, little endian, sin cabecera.
class Flujo {
    struct Estado;
    std::unique_ptr<Estado> e;
public:
    explicit Flujo(const char *ruta);
    ~Flujo();
    uint32_t hz() const;
    uint32_t pares() const;
    uint32_t paso() const;
    uint64_t bytes() const;
    uint64_t audio() const; // bytes hasta el final de los grupos, sin la cola de etiquetas
    const std::vector<unsigned char>& etiquetas() const;
    uint32_t expansiones() const;
    bool verificado() const;
    // Devuelve false si otro salto invalidó el pedido antes de terminar.
    bool leer(uint32_t inicio, uint32_t cantidad, void *pcm,
              const std::atomic<uint64_t> *serie=nullptr, uint64_t pedido=0);
};
}
